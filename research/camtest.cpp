// camtest w h fps bitrate face(-1 leave, 0 off) lock3a(0/1) seconds: the front camera encoding as in our calls. Nothing is kept or sent.
#include <camera/camera_api.h>
#include <camera/camera_encoder.h>
#include <camera/camera_h264avc.h>
#include <screen/screen.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static volatile int frames, bytes, seen;
static void onVideo(camera_handle_t, camera_buffer_t *b, void *) { frames++; bytes += b->framedesc.compvid.bufsize; }
static void onStatus(camera_handle_t, camera_devstatus_t, uint16_t, void *) {}
#define TRY(x) do { const int e = (x); if (e) printf("%s: %d\n", #x, e); } while (0)
int main(int c, char **v)
{
    if (c < 8) return 0;
    const unsigned w = atoi(v[1]), h = atoi(v[2]); const double fps = atof(v[3]);
    // A small black window to own the group the camera's self-view joins; the self-view itself stays hidden.
    screen_context_t ctx; screen_window_t win; screen_buffer_t buf; int size[2] = { 8, 8 }, usage = SCREEN_USAGE_WRITE, rect[4] = { 0, 0, 8, 8 };
    if (screen_create_context(&ctx, 0) || screen_create_window(&win, ctx)) { perror("screen"); return 1; }
    screen_create_window_group(win, "hbcamtest");
    screen_set_window_property_iv(win, SCREEN_PROPERTY_USAGE, &usage);
    screen_set_window_property_iv(win, SCREEN_PROPERTY_BUFFER_SIZE, size);
    screen_set_window_property_iv(win, SCREEN_PROPERTY_SIZE, size);
    screen_create_window_buffers(win, 1);
    screen_get_window_property_pv(win, SCREEN_PROPERTY_RENDER_BUFFERS, (void **)&buf);
    screen_post_window(win, buf, 1, rect, 0);
    screen_flush_context(ctx, SCREEN_WAIT_IDLE);
    camera_handle_t cam;
    const int e = camera_open(CAMERA_UNIT_FRONT, CAMERA_MODE_RW, &cam);
    if (e) { printf("camera_open: %d\n", e); return 1; }
    TRY(camera_set_vf_mode(cam, CAMERA_VFMODE_VIDEO));
    TRY(camera_set_vf_property(cam, CAMERA_IMGPROP_WIN_GROUPID, "hbcamtest", CAMERA_IMGPROP_WIN_ID, "hbcamtestvf", CAMERA_IMGPROP_WIDTH, w,
                               CAMERA_IMGPROP_HEIGHT, h, CAMERA_IMGPROP_ROTATION, 0, CAMERA_IMGPROP_FRAMERATE, fps));
    TRY(camera_set_video_property(cam, CAMERA_IMGPROP_WIDTH, w, CAMERA_IMGPROP_HEIGHT, h, CAMERA_IMGPROP_FRAMERATE, fps, CAMERA_IMGPROP_ROTATION, 0,
                                  CAMERA_IMGPROP_VIDEOCODEC, CAMERA_VIDEOCODEC_H264, CAMERA_IMGPROP_AUDIOCODEC, CAMERA_AUDIOCODEC_NONE));
    TRY(camera_set_videoencoder_parameter(cam, CAMERA_H264AVC_PROFILE, CAMERA_H264AVC_PROFILE_BASELINE, CAMERA_H264AVC_BITRATE, atoi(v[4]), CAMERA_H264AVC_KEYFRAMEINTERVAL, int(fps) * 4, CAMERA_H264AVC_RATECONTROL, CAMERA_H264AVC_RATECONTROL_CBR));
    TRY(camera_start_viewfinder(cam, 0, onStatus, 0));
    if (atoi(v[5]) == 0) TRY(camera_set_3a_face_priority(cam, CAMERA_3A_NONE));
    TRY(camera_start_encode(cam, 0, onVideo, 0, onStatus, 0));
    sleep(3);
    if (atoi(v[6])) TRY(camera_set_3a_lock(cam, CAMERA_3A_AUTOEXPOSURE | CAMERA_3A_AUTOWHITEBALANCE));
    frames = bytes = seen = 0;
    sleep(atoi(v[7]));
    printf("encoded %.1f fps, %d kbit/s\n", double(frames) / atoi(v[7]), bytes / atoi(v[7]) * 8 / 1000);
    camera_stop_encode(cam);
    camera_stop_viewfinder(cam);
    camera_close(cam);
}
