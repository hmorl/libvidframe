#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>

#include "vidframe.h"

struct VideoContext {
    double duration;
    int width;
    int height;

    int video_stream_index;
    struct AVFormatContext* format_ctx;
    struct AVCodecContext* codec_ctx;
    struct AVStream* video_stream;
    struct AVFrame* frame;
    struct AVFrame* sw_frame;
    struct AVPacket* packet;
    struct SwsContext* sws_ctx;
    struct AVBufferRef* hw_device_ctx;
    int hw_pix_fmt;
    int src_pix_fmt;
};

static enum AVPixelFormat find_fmt_by_hw_type(const enum AVHWDeviceType type) {
    switch (type) {
        case AV_HWDEVICE_TYPE_VAAPI:
            return AV_PIX_FMT_VAAPI;
        case AV_HWDEVICE_TYPE_DXVA2:
            return AV_PIX_FMT_DXVA2_VLD;
        case AV_HWDEVICE_TYPE_D3D11VA:
            return AV_PIX_FMT_D3D11;
        case AV_HWDEVICE_TYPE_VIDEOTOOLBOX:
            return AV_PIX_FMT_VIDEOTOOLBOX;
        case AV_HWDEVICE_TYPE_CUDA:
            return AV_PIX_FMT_CUDA;
        case AV_HWDEVICE_TYPE_QSV:
            return AV_PIX_FMT_QSV;
        default:
            return AV_PIX_FMT_NONE;
    }
}

static enum AVPixelFormat get_hw_format(AVCodecContext* ctx, const enum AVPixelFormat* pix_fmts) {
    const enum AVPixelFormat* p;
    VideoContext* vctx = (VideoContext*)ctx->opaque;

    for (p = pix_fmts; *p != AV_PIX_FMT_NONE; p++) {
        if (*p == vctx->hw_pix_fmt)
            return *p;
    }

    return AV_PIX_FMT_NONE;
}

static int hw_decoder_init(VideoContext* vctx, const enum AVHWDeviceType type) {
    if (av_hwdevice_ctx_create(&vctx->hw_device_ctx, type, NULL, NULL, 0) < 0)
        return -1;

    vctx->hw_pix_fmt = find_fmt_by_hw_type(type);
    vctx->codec_ctx->hw_device_ctx = av_buffer_ref(vctx->hw_device_ctx);
    vctx->codec_ctx->opaque = vctx;
    vctx->codec_ctx->get_format = get_hw_format;

    return 0;
}

VfResult vf_open(VideoContext* ctx, const char* filepath) {
    if (!ctx || !filepath) {
        return VF_ERROR_INVALID_PARAMETER;
    }

    if (avformat_open_input(&ctx->format_ctx, filepath, NULL, NULL) != 0) {
        vf_close(ctx);
        return VF_ERROR_FILE_NOT_FOUND;
    }

    if (avformat_find_stream_info(ctx->format_ctx, NULL) < 0) {
        vf_close(ctx);
        return VF_ERROR_INVALID_FORMAT;
    }

    const AVCodec* codec = NULL;
    int video_stream_index =
        av_find_best_stream(ctx->format_ctx, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);

    if (video_stream_index < 0) {
        vf_close(ctx);
        return VF_ERROR_NO_VIDEO_STREAM;
    }

    if (!codec) {
        vf_close(ctx);
        return VF_ERROR_CODEC_NOT_SUPPORTED;
    }

    ctx->video_stream_index = video_stream_index;
    ctx->video_stream = ctx->format_ctx->streams[video_stream_index];

    ctx->codec_ctx = avcodec_alloc_context3(codec);
    if (!ctx->codec_ctx) {
        vf_close(ctx);
        return VF_ERROR_ALLOCATION_FAILED;
    }

    if (avcodec_parameters_to_context(ctx->codec_ctx, ctx->video_stream->codecpar) < 0) {
        vf_close(ctx);
        return VF_ERROR_INVALID_FORMAT;
    }

    ctx->hw_pix_fmt = AV_PIX_FMT_NONE;

#if defined(__APPLE__)
    hw_decoder_init(ctx, AV_HWDEVICE_TYPE_VIDEOTOOLBOX);
#endif

    // ctx->codec_ctx->thread_count = 0;
    if (avcodec_open2(ctx->codec_ctx, codec, NULL) < 0) {
        vf_close(ctx);
        return VF_ERROR_CODEC_NOT_SUPPORTED;
    }

    if (ctx->video_stream->duration != AV_NOPTS_VALUE) {
        ctx->duration = ctx->video_stream->duration * av_q2d(ctx->video_stream->time_base);
    } else if (ctx->format_ctx->duration != AV_NOPTS_VALUE) {
        ctx->duration = ctx->format_ctx->duration / (double)AV_TIME_BASE;
    } else {
        ctx->duration = 0.0;
    }

    ctx->width = ctx->codec_ctx->width;
    ctx->height = ctx->codec_ctx->height;

    ctx->frame = av_frame_alloc();
    ctx->sw_frame = av_frame_alloc();
    ctx->packet = av_packet_alloc();

    if (!ctx->packet || !ctx->frame) {
        vf_close(ctx);
        return VF_ERROR_ALLOCATION_FAILED;
    }

    return VF_SUCCESS;
}

void vf_close(VideoContext* ctx) {
    if (ctx->sws_ctx) {
        sws_freeContext(ctx->sws_ctx);
    }
    if (ctx->packet) {
        av_packet_free(&ctx->packet);
    }
    if (ctx->frame) {
        av_frame_free(&ctx->frame);
    }
    if (ctx->sw_frame) {
        av_frame_free(&ctx->sw_frame);
    }
    if (ctx->codec_ctx) {
        avcodec_free_context(&ctx->codec_ctx);
    }
    if (ctx->format_ctx) {
        avformat_close_input(&ctx->format_ctx);
    }

    memset(ctx, 0, sizeof(VideoContext));
}

VideoFrame* vf_create_frame(VideoContext* ctx) {
    if (!ctx || ctx->width <= 0 || ctx->height <= 0) {
        return NULL;
    }

    VideoFrame* frame = calloc(1, sizeof(VideoFrame));
    if (!frame) {
        return NULL;
    }

    frame->data = calloc(1, ctx->width * ctx->height * 3);
    if (!frame->data) {
        free(frame);
        return NULL;
    }

    frame->width = ctx->width;
    frame->height = ctx->height;
    frame->timestamp = 0.0;

    return frame;
}

void vf_destroy_frame(VideoFrame* frame) {
    if (!frame) {
        return;
    }

    free(frame->data);
    free(frame);
}

int vf_get_width(VideoContext* ctx) {
    return ctx->width;
}

int vf_get_height(VideoContext* ctx) {
    return ctx->height;
}

double vf_get_duration(VideoContext* ctx) {
    return ctx->duration;
}

VfResult vf_read_next_frame(VideoContext* ctx, VideoFrame* frame) {
    if (!ctx || !frame || !ctx->format_ctx || !ctx->codec_ctx) {
        return VF_ERROR_INVALID_PARAMETER;
    }

    while (av_read_frame(ctx->format_ctx, ctx->packet) >= 0) {
        if (ctx->packet->stream_index != ctx->video_stream_index) {
            av_packet_unref(ctx->packet);
            continue;
        }

        int result = avcodec_send_packet(ctx->codec_ctx, ctx->packet);
        if (result < 0) {
            return VF_ERROR_DECODE_FAILED;
        }

        result = avcodec_receive_frame(ctx->codec_ctx, ctx->frame);
        if (result == AVERROR(EAGAIN)) {
            av_packet_unref(ctx->packet);
            continue;
        } else if (result == AVERROR_EOF) {
            av_packet_unref(ctx->packet);
            return VF_ERROR_EOF;
        } else if (result < 0) {
            return VF_ERROR_DECODE_FAILED;
        }
        av_packet_unref(ctx->packet);

        AVFrame* out_frame = ctx->frame;

        if (ctx->frame->format == ctx->hw_pix_fmt) {
            if (av_hwframe_transfer_data(ctx->sw_frame, ctx->frame, 0) < 0)
                return VF_ERROR_DECODE_FAILED;

            out_frame = ctx->sw_frame;
        }

        if (!ctx->sws_ctx || ctx->src_pix_fmt != out_frame->format) {
            if (ctx->sws_ctx) {
                sws_freeContext(ctx->sws_ctx);
                ctx->sws_ctx = NULL;
            }

            ctx->sws_ctx = sws_getContext(out_frame->width, out_frame->height, out_frame->format,
                                          out_frame->width, out_frame->height, AV_PIX_FMT_RGB24,
                                          SWS_FAST_BILINEAR, NULL, NULL, NULL);
            ctx->src_pix_fmt = out_frame->format;
        }

        const int stride = ctx->width * 3;
        sws_scale(ctx->sws_ctx, (const uint8_t* const*)out_frame->data, out_frame->linesize, 0,
                  out_frame->height, &frame->data, &stride);

        int64_t pts = (ctx->frame->best_effort_timestamp != AV_NOPTS_VALUE)
                          ? ctx->frame->best_effort_timestamp
                          : ctx->frame->pts;
        frame->timestamp = pts * av_q2d(ctx->video_stream->time_base);

        return VF_SUCCESS;
    }

    return VF_ERROR_EOF;
}

VfResult vf_seek_frame(VideoContext* ctx, double seconds) {
    if (seconds < 0.0) {
        return VF_ERROR_INVALID_PARAMETER;
    }

    int64_t timestamp = (int64_t)(seconds / av_q2d(ctx->video_stream->time_base));

    if (av_seek_frame(ctx->format_ctx, ctx->video_stream_index, timestamp, AVSEEK_FLAG_BACKWARD) <
        0) {
        return VF_ERROR_SEEK_FAILED;
    }

    avcodec_flush_buffers(ctx->codec_ctx);
    return VF_SUCCESS;
}

const char* vf_get_result_string(VfResult result) {
    switch (result) {
        case VF_SUCCESS:
            return "Success";
        case VF_ERROR_FILE_NOT_FOUND:
            return "File not found or cannot be opened";
        case VF_ERROR_INVALID_FORMAT:
            return "Invalid or unsupported file format";
        case VF_ERROR_NO_VIDEO_STREAM:
            return "No video stream found in file";
        case VF_ERROR_CODEC_NOT_SUPPORTED:
            return "Video codec not supported";
        case VF_ERROR_ALLOCATION_FAILED:
            return "Allocation failed, possibly out of memory";
        case VF_ERROR_SEEK_FAILED:
            return "Failed to seek to specified time";
        case VF_ERROR_DECODE_FAILED:
            return "Failed to decode frame";
        case VF_ERROR_INVALID_PARAMETER:
            return "Invalid parameter";
        case VF_ERROR_EOF:
            return "End of file";
        default:
            return "Unknown error";
    }
}
