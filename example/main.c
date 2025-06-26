#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raylib.h"
#include "vidframe.h"

int main(void) {
    const int screenWidth = 800;
    const int screenHeight = 450;
    InitWindow(screenWidth, screenHeight, "vidframe example");
    SetTargetFPS(60);
    SetWindowState(FLAG_WINDOW_RESIZABLE);

    const char* videoFilePathParts[] = {GetApplicationDirectory(), "../assets/test.mov"};
    const char* videoFilePath = TextJoin(videoFilePathParts, 2, "");

    VideoContext videoCtx = {0};

    int result = vf_open(&videoCtx, videoFilePath);
    if (result != VF_SUCCESS) {
        TraceLog(LOG_ERROR, "Failed to create video context. Error: %s",
                 vf_get_result_string(result));
        return -1;
    }

    VideoFrame* frame = vf_create_frame(&videoCtx);
    if (!frame) {
        TraceLog(LOG_ERROR, "Failed to create video frame");
        return -1;
    }

    double videoStartTime = GetTime();
    double nextFrameTimestamp = -1.0;

    Texture2D texture = {0};

    bool hasNextFrame = false;

    if (vf_read_next_frame(&videoCtx, frame) == VF_SUCCESS) {
        nextFrameTimestamp = frame->timestamp;
        hasNextFrame = true;

        Image image = {.data = frame->data,
                       .width = frame->width,
                       .height = frame->height,
                       .mipmaps = 1,
                       .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8};
        texture = LoadTextureFromImage(image);
    }

    while (!WindowShouldClose()) {
        SetWindowTitle(TextFormat("FPS: %d", GetFPS()));

        double currentTime = GetTime();
        double videoTime = currentTime - videoStartTime;

        if (hasNextFrame && videoTime >= nextFrameTimestamp) {
            UpdateTexture(texture, frame->data);

            if (vf_read_next_frame(&videoCtx, frame) == VF_SUCCESS) {
                nextFrameTimestamp = frame->timestamp;
            } else {
                hasNextFrame = false;
            }
        }

        BeginDrawing();
        {
            ClearBackground(BLACK);

            Rectangle src = {0, 0, frame->width, frame->height};
            Rectangle dest = {0, 0, GetScreenWidth(), GetScreenHeight()};
            DrawTexturePro(texture, src, dest, (Vector2){0, 0}, 0.0f, WHITE);
        }
        EndDrawing();
    }

    UnloadTexture(texture);
    vf_destroy_frame(frame);
    vf_close(&videoCtx);

    CloseWindow();
    return 0;
}
