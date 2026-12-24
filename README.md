# camlog-patch

Switches off the debug log that BlackBerry 10's camera service encrypts on every frame, on a rooted phone, for every
app that uses the camera. In a video call the service leaves more of the CPU to the call.

The service's busiest thread, in % of a core, front camera encoding 640x480 at 30 fps (29.6 to 29.9 encoded), clock held at
full, OS 10.3.3:

| debug log | Classic (MSM8960) | Passport (MSM8974) |
|---|---|---|
| on, as shipped | 40.4 | 27.1 |
| off | 25.4 | 17.2 |
| on again | 40.3 | 26.7 |

Measure at full clock (`research/spin.c` holds it there): with little else running the phone clocks down until the work
just fits, and the percentages come out the same.

## Why a patch

`camera2-qcom` runs Qualcomm's `libCameraPlatform_asic_AF.so`, on the Passport `libCameraPlatform_asic_BF.so`. Its `CameraMessageVariadic` formats every debug message of
levels 3 to 6 and encrypts it with DES, one bit to a byte, eight characters at a time, into a 64 KB buffer in memory,
`CameraOSRamLog`. That took a third of the thread `omxcameradispatcher`. The cipher protects Qualcomm's text. It has nothing
to do with pictures, video or calls.

The library has a switch, `debugramlog=no` under `[camera]` in `/lib/firmware/isp/qcomcfg.ini`, read once when the library
starts. The file isn't there, and the folder is on the read-only OS image. The option ends up as one word in the
library's data, 1 by default, checked at every message. Root can write another process's memory through
`/proc/<pid>/as`, so `camlog` sets that word to 0. Nothing restarts.

## Build

```sh
./build.sh
```

Needs Docker. Packs `build/camera-log.zip`.

## Install

On the phone, as root, with the root installer:

```sh
/var/rootdata/installer /path/to/camera-log.zip
```

It copies the addon to `/var/addons/camera-log`, trusts `camlog`, and runs `init/start.sh` in the background now and at
every boot once root is up. `start.sh` tries every 3 seconds for 3 minutes, then once a minute, until the camera library is there, and ends. It logs to
`/var/log/installer.log`, lines starting `[CAMLOG]`.

## Good to know

- **It writes only to the two libraries it knows,** the only two in the 10.3.3 image. Two instructions and a literal in the
  code, and the eight options in the data, have to be what they were in the library taken apart. Anything else is refused, with nothing written.
- **If the camera service restarts,** the log is on again until the next boot, or until `start.sh` is run again.
- **Undo:** `/var/addons/camera-log/init/camlog on`. **Remove:** delete `/var/addons/camera-log` and reboot.

## `camlog`

```
camlog        shows the debug log's state
camlog off    stops it
camlog on     as shipped
```

Exit 0 done, 2 the service or its library isn't up yet, 1 anything else.

## Files

| path | what |
|---|---|
| `src/camlog.c` | the tool |
| `addon/` | the addon: `MANIFEST`, `init/start.sh`, `init/perms`, `init/trusted` |
| `build.sh` | builds `build/camera-log.zip` |
| `research/camtest.cpp` | runs the front camera as a call does (`camtest 640 480 30 570000 -1 0 7`), keeps nothing |
| `research/tsample.c` | a process's threads: CPU time and where they run, read from `/proc/<pid>/as` |
| `research/spin.c` | priority 1 load that keeps the clock at full |
