#include <stdbool.h>
#include <stdio.h>

#include "minunit.h"
#include "vidframe.h"

MU_TEST(test_open_close) {
    VideoContext ctx = {0};
    int result = vf_open(&ctx, "assets/test.mov");
    mu_check(result == VF_SUCCESS);

    vf_close(&ctx);
    VideoContext zero_ctx = {0};
    mu_check(memcmp(&ctx, &zero_ctx, sizeof(VideoContext)) == 0);

    result = vf_open(&ctx, "file-that-doesnt-exist.mov");
    mu_check(result == VF_ERROR_FILE_NOT_FOUND);
    vf_close(&ctx);

    mu_check(memcmp(&ctx, &zero_ctx, sizeof(VideoContext)) == 0);

    result = vf_open(&ctx, NULL);
    mu_check(result == VF_ERROR_INVALID_PARAMETER);
    vf_close(&ctx);
}

MU_TEST(test_get_properties) {
    VideoContext ctx = {0};

    int result = vf_open(&ctx, "assets/test.mov");
    mu_assert(result == VF_SUCCESS, "Failed to open test video");

    int width = vf_get_width(&ctx);
    mu_assert_int_eq(1920, width);

    int height = vf_get_height(&ctx);
    mu_assert_int_eq(1080, height);

    double duration = vf_get_duration(&ctx);
    mu_assert_double_eq(4.0, duration);

    vf_close(&ctx);
}

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} Colour;

Colour get_pixel(const uint8_t* data, int width, int height, int x, int y) {
    if (x < 0 || x >= width || y < 0 || y >= height) {
        Colour black = {0, 0, 0};
        return black;
    }

    int offset = y * width * 3 + x * 3;

    Colour pixel;
    pixel.r = data[offset];
    pixel.g = data[offset + 1];
    pixel.b = data[offset + 2];

    return pixel;
}

bool is_mostly_red(Colour pixel) {
    return pixel.r > pixel.g && pixel.r > pixel.b;
}

bool is_mostly_green(Colour pixel) {
    return pixel.g > pixel.r && pixel.g > pixel.b;
}

bool is_mostly_blue(Colour pixel) {
    return pixel.b > pixel.r && pixel.b > pixel.g;
}

bool is_black(Colour pixel) {
    return pixel.r == 0 && pixel.g == 0 && pixel.b == 0;
}

VfResult advance_n_frames(VideoContext* ctx, VideoFrame* frame, int n) {
    for (int i = 0; i < n; i++) {
        int result = vf_read_next_frame(ctx, frame);
        if (result != VF_SUCCESS) {
            return result;
        }
    }

    return VF_SUCCESS;
}

MU_TEST(test_get_frames) {
    VideoContext ctx = {0};
    int result = vf_open(&ctx, "assets/test.mov");

    mu_assert(result == VF_SUCCESS, "Failed to open test video");

    result = vf_seek_frame(&ctx, -1.0);
    mu_check(result == VF_ERROR_INVALID_PARAMETER);

    result = vf_seek_frame(&ctx, 0.0);
    mu_check(result == VF_SUCCESS);

    VideoFrame* frame = vf_create_frame(&ctx);
    mu_check(frame);
    mu_assert_int_eq(1920, frame->width);
    mu_assert_int_eq(1080, frame->height);

    result = vf_read_next_frame(&ctx, frame);
    mu_check(result == VF_SUCCESS);
    mu_check(is_black(get_pixel(frame->data, frame->width, frame->height, 320, 540)));
    mu_assert_double_eq(0.0, frame->timestamp);

    const int test_vid_fps = 30;
    const int half_sec = test_vid_fps / 2;

    result = advance_n_frames(&ctx, frame, half_sec);
    mu_check(result == VF_SUCCESS);
    mu_assert_double_eq(0.5, frame->timestamp);
    mu_check(is_mostly_red(get_pixel(frame->data, frame->width, frame->height, 320, 540)));

    result = advance_n_frames(&ctx, frame, half_sec);
    mu_check(result == VF_SUCCESS);
    mu_assert_double_eq(1.0, frame->timestamp);
    mu_check(is_mostly_green(get_pixel(frame->data, frame->width, frame->height, 960, 540)));

    result = advance_n_frames(&ctx, frame, half_sec);
    mu_check(result == VF_SUCCESS);
    mu_assert_double_eq(1.5, frame->timestamp);
    mu_check(is_mostly_blue(get_pixel(frame->data, frame->width, frame->height, 1600, 540)));

    result = advance_n_frames(&ctx, frame, half_sec);
    mu_check(result == VF_SUCCESS);
    mu_assert_double_eq(2.0, frame->timestamp);
    mu_check(is_mostly_red(get_pixel(frame->data, frame->width, frame->height, 960, 180)));

    result = advance_n_frames(&ctx, frame, half_sec);
    mu_check(result == VF_SUCCESS);
    mu_assert_double_eq(2.5, frame->timestamp);
    mu_check(is_mostly_green(get_pixel(frame->data, frame->width, frame->height, 960, 540)));

    result = advance_n_frames(&ctx, frame, half_sec);
    mu_check(result == VF_SUCCESS);
    mu_assert_double_eq(3.0, frame->timestamp);
    mu_check(is_mostly_blue(get_pixel(frame->data, frame->width, frame->height, 960, 900)));

    result = advance_n_frames(&ctx, frame, half_sec);
    mu_check(result == VF_SUCCESS);
    mu_assert_double_eq(3.5, frame->timestamp);
    mu_check(is_black(get_pixel(frame->data, frame->width, frame->height, 960, 900)));

    result = advance_n_frames(&ctx, frame, half_sec);
    mu_check(result == VF_ERROR_EOF);
    mu_check(is_black(get_pixel(frame->data, frame->width, frame->height, 540, 900)));

    vf_destroy_frame(frame);
    vf_close(&ctx);
}

int main() {
    MU_RUN_TEST(test_open_close);
    MU_RUN_TEST(test_get_properties);
    MU_RUN_TEST(test_get_frames);

    MU_REPORT();

    return MU_EXIT_CODE;
}