#include <raylib.h>
#include "miniaudio.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <complex.h>

#define FFT_SIZE 1024
#define BINS 64

float g_in_raw[FFT_SIZE] = {0};
float g_in_win[FFT_SIZE] = {0};
float complex g_out_raw[FFT_SIZE] = {0};
float g_out_log[BINS] = {0};
float g_out_smooth[BINS] = {0};

typedef struct {
    ma_node_base base;
} visualizer_node;

// Shift incoming audio into the rolling FFT buffer
void push_sample(float sample) {
    for (int i = 0; i < FFT_SIZE - 1; i++) {
        g_in_raw[i] = g_in_raw[i + 1];
    }
    g_in_raw[FFT_SIZE - 1] = sample;
}

void visualizer_node_process(ma_node* pNode, const float** ppFramesIn, ma_uint32* pFrameCountIn,
                             float** ppFramesOut, ma_uint32* pFrameCountOut)
{
    const float* pIn = ppFramesIn[0];
    float* pOut = ppFramesOut[0];
    ma_uint32 frames = *pFrameCountIn;
    ma_uint32 channels = ma_node_get_input_channels(pNode, 0);

    for (ma_uint32 i = 0; i < frames * channels; i++) {
        pOut[i] = pIn[i];
    }
    for (ma_uint32 i = 0; i < frames; i++) {
        push_sample(pIn[i * channels]);
    }

    *pFrameCountOut = frames;
}

static ma_node_vtable g_visualizer_vtable = {
    visualizer_node_process,
    NULL,
    1,
    1,
    MA_NODE_FLAG_PASSTHROUGH
};

// Tsoding's recursive Cooley-Tukey FFT
void fft(float in[], size_t stride, float complex out[], size_t n) {
    if (n == 1) {
        out[0] = in[0];
        return;
    }
    fft(in, stride * 2, out, n / 2);
    fft(in + stride, stride * 2, out + n / 2, n / 2);

    for (size_t k = 0; k < n / 2; k++) {
        float t = (float)k / n;
        float complex v = cexpf(-2.0f * I * PI * t) * out[k + n / 2];
        float complex e = out[k];
        out[k] = e + v;
        out[k + n / 2] = e - v;
    }
}

float amp_db(float complex z) {
    float a = fabsf(crealf(z));
    float b = fabsf(cimagf(z));
    return logf(a * a + b * b + 1e-6f);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "PLEASE PROVIDE A MUSIC FILE\n");
        return 1;
    }

    ma_engine engine;
    if (ma_engine_init(NULL, &engine) != MA_SUCCESS) return -1;

    visualizer_node visNode;
    ma_uint32 channels = ma_engine_get_channels(&engine);
    ma_node_config nodeConfig = ma_node_config_init();
    nodeConfig.vtable = &g_visualizer_vtable;
    nodeConfig.pInputChannels = &channels;
    nodeConfig.pOutputChannels = &channels;

    if (ma_node_init(ma_engine_get_node_graph(&engine), &nodeConfig, NULL, &visNode.base) != MA_SUCCESS) {
        ma_engine_uninit(&engine);
        return -1;
    }
    ma_node_attach_output_bus(&visNode.base, 0, ma_engine_get_endpoint(&engine), 0);

    ma_sound song;
    if (ma_sound_init_from_file(&engine, argv[1], 0, NULL, NULL, &song) != MA_SUCCESS) {
        ma_node_uninit(&visNode.base, NULL);
        ma_engine_uninit(&engine);
        return -1;
    }
    ma_node_attach_output_bus(&song, 0, &visNode.base, 0);
    ma_sound_start(&song);

    InitWindow(1600, 900, "Musializer Style");
    SetTargetFPS(120);
    float musicHue = 0.0f;
    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        // 1. Apply Hann window so edges don't snap/jitter
        for (size_t i = 0; i < FFT_SIZE; i++) {
            float t = (float)i / (FFT_SIZE - 1);
            float hann = 0.5f - 0.5f * cosf(2.0f * PI * t);
            g_in_win[i] = g_in_raw[i] * hann;
        }

        // 2. Run FFT
        fft(g_in_win, 1, g_out_raw, FFT_SIZE);

        // 3. Group frequencies logarithmically into BINS
        float step = 1.06f;
        float lowf = 1.0f;
        size_t m = 0;
        float max_amp = 1.0f;

        for (float f = lowf; (size_t)f < FFT_SIZE / 2 && m < BINS; f = ceilf(f * step)) {
            float f1 = ceilf(f * step);
            float a = 0.0f;
            for (size_t q = (size_t)f; q < FFT_SIZE / 2 && q < (size_t)f1; q++) {
                float b = amp_db(g_out_raw[q]);
                if (b > a) a = b;
            }
            if (a < 0.0f) a = 0.0f;
            g_out_log[m] = a;
            if (max_amp < a) max_amp = a;
            m++;
        }
        float smoothness = 8.0f;
        float bassEnergy = 0.0f;
        size_t bassBins = (m < 6) ? m : 6;

        for (size_t i = 0; i < m; i++) {
            float norm = g_out_log[i] / max_amp;
            g_out_smooth[i] += (norm - g_out_smooth[i]) * smoothness * dt;
            if (i < bassBins) bassEnergy += g_out_smooth[i];
        }
        bassEnergy /= bassBins;
        musicHue = fmodf(musicHue + (6.0f + bassEnergy * 55.0f) * dt, 360.0f);
        BeginDrawing();
        ClearBackground(CLITERAL(Color){18, 18, 24, 255});

        int w = GetScreenWidth();
        int h = GetScreenHeight();
        float cellWidth = (float)w / m;

        for (size_t i = 0; i < m; i++) {
            float t = g_out_smooth[i];
            float hue = fmodf(((float)i / m) * 240.0f + musicHue + t * 45.0f, 360.0f);
            float brightness = 0.4f + 0.6f * t;
            Color color = ColorFromHSV(hue, 0.8f, brightness);

            float barH = h * 0.8f * t;
            float barW = ceilf(cellWidth) - 4.0f;
            if (barW < 2.0f) barW = 2.0f;

            DrawRectangle(
                (int)(i * cellWidth + 2.0f),
                (int)(h - barH),
                (int)barW,
                (int)barH,
                color
            );
        }

        EndDrawing();
    }

    CloseWindow();
    ma_sound_uninit(&song);
    ma_node_uninit(&visNode.base, NULL);
    ma_engine_uninit(&engine);
    return 0;
}
