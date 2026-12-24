// Shows or switches the camera service's encrypted debug log (camera2-qcom, libCameraPlatform_asic_AF.so or _BF.so).
//
//   camlog        shows it
//   camlog off    stops it: no message is formatted for it or encrypted any more
//   camlog on     as shipped
//
// Exit: 0 done; 2 the service or its library isn't up yet, try later; 1 anything else, nothing written.
// Writes one 32-bit word of the running service through /proc/<pid>/as, and only if the library's code reads that word
// where the ones taken apart do (README.md) and the eight options around it look right.
#include <devctl.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/procfs.h>
#include <unistd.h>

enum { kLater = 2, kMaxMaps = 4096, kOption = 5 };
static const char kService[] = "camera2-qcom", kFamily[] = "libCameraPlatform_";
// By library, offsets in it: the options (one word each, debugramlog the sixth), whether they were set up, and in
// CameraMessageVariadic the two instructions and the literal that lead to debugramlog, with what they hold.
static const struct Library {
  const char *name;
  uint32_t options, ready, code, literal;
  uint32_t codeWords[2], literalWord;
} kLibraries[] = {
    {"libCameraPlatform_asic_AF.so", 0x512e8, 0x5149c, 0x20840, 0x20abc, {0x447b4b9e, 0x3440f8d3}, 0x00030676}, // MSM8960
    {"libCameraPlatform_asic_BF.so", 0x53808, 0x539bc, 0x27f90, 0x2820c, {0x447b4b9e, 0x3444f8d3}, 0x0002b442}, // MSM8974
};

static int get(int fd, uint32_t at, void *to, size_t n) { return pread(fd, to, n, (off_t)at) == (ssize_t)n; }

// The service's /proc/<pid>/as, or -1.
static int openService(int flags, int *pid) {
  DIR *d = opendir("/proc");
  struct dirent *e;
  int fd = -1;
  while (d && fd < 0 && (e = readdir(d))) {
    char path[64], name[256];
    const int p = atoi(e->d_name);
    if (p <= 0) {
      continue;
    }
    snprintf(path, sizeof path, "/proc/%d/exefile", p);
    const int f = open(path, O_RDONLY);
    if (f < 0) {
      continue;
    }
    const ssize_t n = read(f, name, sizeof name - 1);
    close(f);
    if (n <= 0) {
      continue;
    }
    name[n] = 0;
    const char *base = strrchr(name, '/');
    if (strcmp(base ? base + 1 : name, kService) == 0) {
      snprintf(path, sizeof path, "/proc/%d/as", p);
      fd = open(path, flags);
      *pid = p;
    }
  }
  if (d) {
    closedir(d);
  }
  return fd;
}

// Where the library is loaded, and which it is; 0 if none is. *other: one of the same family that isn't known is.
static uint32_t findLibrary(int fd, const struct Library **which, int *other) {
  static procfs_mapinfo m[kMaxMaps];
  int n = 0;
  *other = 0;
  if (devctl(fd, DCMD_PROC_MAPINFO, m, sizeof m, &n) != EOK) {
    return 0;
  }
  for (int i = 0; i < n && i < kMaxMaps; ++i) {
    struct {
      procfs_debuginfo info;
      char path[1024];
    } u;
    memset(&u, 0, sizeof u);
    u.info.vaddr = m[i].vaddr;
    if (devctl(fd, DCMD_PROC_MAPDEBUG, &u, sizeof u, NULL) != EOK) {
      continue;
    }
    const char *base = strrchr(u.info.path, '/');
    base = base ? base + 1 : u.info.path;
    for (size_t k = 0; k < sizeof kLibraries / sizeof *kLibraries; ++k) {
      if (strcmp(base, kLibraries[k].name) == 0) {
        *which = &kLibraries[k];
        return (uint32_t)m[i].vaddr; // regions come in order: the first is the code, at the load address
      }
    }
    *other |= strncmp(base, kFamily, sizeof kFamily - 1) == 0;
  }
  return 0;
}

int main(int argc, char **argv) {
  const int off = argc == 2 && strcmp(argv[1], "off") == 0, on = argc == 2 && strcmp(argv[1], "on") == 0;
  if (argc > 2 || (argc == 2 && !off && !on)) {
    printf("usage: camlog [off|on]\n");
    return strcmp(argv[1], "-h") != 0;
  }
  int pid = 0, other = 0;
  const int fd = openService(argc == 2 ? O_RDWR : O_RDONLY, &pid);
  if (fd < 0) {
    printf("%s: %s\n", kService, pid ? strerror(errno) : "not running");
    return pid ? 1 : kLater;
  }
  const struct Library *l = NULL;
  const uint32_t lib = findLibrary(fd, &l, &other);
  if (!lib) {
    printf("%s\n", other ? "the camera library is another chip's: not known" : "the camera library is not loaded yet");
    return other ? 1 : kLater;
  }
  uint32_t code[2], literal;
  if (!get(fd, lib + l->code, code, sizeof code) || !get(fd, lib + l->literal, &literal, sizeof literal) ||
      memcmp(code, l->codeWords, sizeof code) != 0 || literal != l->literalWord) {
    printf("%s is another version: not known\n", l->name);
    return 1;
  }
  uint8_t ready;
  int32_t o[8];
  if (!get(fd, lib + l->ready, &ready, 1) || !get(fd, lib + l->options, o, sizeof o)) {
    printf("read: %s\n", strerror(errno));
    return 1;
  }
  if (!ready) {
    printf("the camera library has not read its options yet\n");
    return kLater;
  }
  for (int i = 0; i < 8; ++i) {
    if (i == kOption ? o[i] != 0 && o[i] != 1 : o[i] != -1) {
      printf("option %d is %d: not what was expected\n", i, (int)o[i]);
      return 1;
    }
  }
  if (argc == 2) {
    const int32_t want = on;
    const uint32_t at = lib + l->options + 4 * kOption;
    if (pwrite(fd, &want, sizeof want, (off_t)at) != sizeof want || !get(fd, at, &o[kOption], 4) || o[kOption] != want) {
      printf("write: %s\n", strerror(errno));
      return 1;
    }
  }
  printf("debug log %s in %s %d\n", o[kOption] ? "on" : "off", kService, pid);
  return 0;
}
