#ifndef VIDFRAME_H
#define VIDFRAME_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double duration;
    int width;
    int height;

    int video_stream_index;
    struct AVFormatContext* format_ctx;
    struct AVCodecContext* codec_ctx;
    struct AVStream* video_stream;
    struct AVFrame* frame;
    struct AVPacket* packet;
    struct SwsContext* sws_ctx;
} VideoContext;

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

VfResult vf_open(VideoContext* ctx, const char* filepath);
void vf_close(VideoContext* ctx);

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
