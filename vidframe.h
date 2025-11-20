#ifndef VIDFRAME_H
#define VIDFRAME_H

#include <stdbool.h>
#include <stdint.h>

typedef struct VideoContext VideoContext;

#ifdef __cplusplus
extern "C" {
#endif

// typedef struct {
//     double duration;
//     int width;
//     int height;

//     int video_stream_index;
//     struct AVFormatContext* format_ctx;
//     struct AVCodecContext* codec_ctx;
//     struct AVStream* video_stream;
//     struct AVFrame* frame;
//     struct AVFrame* sw_frame;
//     struct AVPacket* packet;
//     struct SwsContext* sws_ctx;
//     struct AVBufferRef* hw_device_ctx;
//     int hw_pix_fmt;
//     int src_pix_fmt;
// } VideoContext;

typedef struct {
    uint8_t* data;  // RGB24 pixel data (width * height * 3 bytes)
    int width;
    int height;
    double timestamp;
} VideoFrame;

typedef enum {
    VF_SUCCESS = 0,
    VF_ERROR_FILE_NOT_FOUND = -1,
    VF_ERROR_INVALID_FORMAT = -2,
    VF_ERROR_NO_VIDEO_STREAM = -3,
    VF_ERROR_CODEC_NOT_SUPPORTED = -4,
    VF_ERROR_ALLOCATION_FAILED = -5,
    VF_ERROR_SEEK_FAILED = -6,
    VF_ERROR_DECODE_FAILED = -7,
    VF_ERROR_INVALID_PARAMETER = -8,
    VF_ERROR_EOF = -9,
} VfResult;

VideoContext* vf_create_context();
VfResult vf_open_file(VideoContext* ctx, const char* filepath);
VfResult vf_open_camera(VideoContext* ctx, int device_index);

void vf_close(VideoContext* ctx);

// VfResult vf_open_camera(VfContext* ctx, device_index);

VideoFrame* vf_create_frame(VideoContext* ctx);
void vf_destroy_frame(VideoFrame* frame);

VfResult vf_read_next_frame(VideoContext* ctx, VideoFrame* frame);
VfResult vf_seek_frame(VideoContext* ctx, double seconds);

double vf_get_duration(VideoContext* ctx);

int vf_get_width(VideoContext* ctx);
int vf_get_height(VideoContext* ctx);

const char* vf_get_result_string(VfResult result);

#ifdef __cplusplus
}
#endif
#endif
