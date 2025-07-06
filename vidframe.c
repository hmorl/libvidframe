#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>

#include "vidframe.h"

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

    ctx->video_stream_index = -1;
    for (unsigned int i = 0; i < ctx->format_ctx->nb_streams; i++) {
        if (ctx->format_ctx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            ctx->video_stream_index = i;
            ctx->video_stream = ctx->format_ctx->streams[i];
            break;
        }
    }

    if (ctx->video_stream_index == -1) {
        vf_close(ctx);
        return VF_ERROR_NO_VIDEO_STREAM;
    }

    const AVCodec* codec = avcodec_find_decoder(ctx->video_stream->codecpar->codec_id);
    if (!codec) {
        vf_close(ctx);
        return VF_ERROR_CODEC_NOT_SUPPORTED;
    }

    ctx->codec_ctx = avcodec_alloc_context3(codec);
    if (!ctx->codec_ctx) {
        vf_close(ctx);
        return VF_ERROR_ALLOCATION_FAILED;
    }

    if (avcodec_parameters_to_context(ctx->codec_ctx, ctx->video_stream->codecpar) < 0) {
        vf_close(ctx);
        return VF_ERROR_INVALID_FORMAT;
    }

    ctx->codec_ctx->thread_count = 0;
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

    ctx->sws_ctx =
        sws_getContext(ctx->width, ctx->height, ctx->codec_ctx->pix_fmt, ctx->width, ctx->height,
                       AV_PIX_FMT_RGB24, SWS_FAST_BILINEAR, NULL, NULL, NULL);

    if (!ctx->sws_ctx) {
        vf_close(ctx);
        return VF_ERROR_ALLOCATION_FAILED;
    }

    ctx->frame = av_frame_alloc();
    if (!ctx->frame) {
        vf_close(ctx);
        return VF_ERROR_ALLOCATION_FAILED;
    }

    ctx->packet = av_packet_alloc();
    if (!ctx->packet) {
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
    if (!ctx || !frame || !ctx->format_ctx || !ctx->codec_ctx || !ctx->sws_ctx) {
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

        const int stride = ctx->width * 3;

        sws_scale(ctx->sws_ctx, (const uint8_t* const*)ctx->frame->data, ctx->frame->linesize, 0,
                  ctx->frame->height, &frame->data, &stride);

        frame->timestamp = ctx->frame->pts * av_q2d(ctx->video_stream->time_base);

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
