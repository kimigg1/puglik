#include "app.h"
#include "bsp/esp-bsp.h"
#include "esp_codec_dev.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>

static TaskHandle_t task;
static int pitch, frames, voice;
void audio_notify(void)
{
    if (task)
        xTaskNotifyGive(task);
}
void chirp(int hz)
{
    if (!app.prefs.sound || app.prefs.quiet || app.dark)
        return;
    pitch = LV_CLAMP(120, hz, 1750);
    voice = app.pet.clip;
    frames = 0;
    audio_notify();
}
static void generate(int16_t *out)
{
    static float phase;
    if (!frames)
        phase = 0;
    for (int i = 0; i < 320; i++) {
        float t = (frames * 320 + i) / 3200.f;
        float hz = pitch * (.83f + .35f * t);
        if (voice == MOOD_LOVE || voice == MOOD_COMFY)
            hz = 340 + 48 * sinf(t * 33);
        else if (voice == MOOD_ANGRY || voice == MOOD_FURIOUS || voice == MOOD_ANNOYED)
            hz = 185 - 70 * t + 22 * sinf(t * 72);
        else if (voice == MOOD_SAD || voice == MOOD_SLEEPY || voice == MOOD_HURT)
            hz = pitch * (1 - .5f * t);
        else if (voice == MOOD_DIZZY || voice == MOOD_SHOCKED)
            hz = 640 + 250 * sinf(t * 21);
        else if (voice == MOOD_HAPPY || voice == MOOD_GIGGLE || voice == MOOD_SING)
            hz += t > .45f ? 210 : 0;
        else if (voice == MOOD_CAT || voice == MOOD_CHEEKY)
            hz += 135 * sinf(t * 5);
        phase += hz * .00039269908f;
        out[i] = (int16_t)(3200 * sinf(phase) * sinf(t * 3.14159265f));
    }
    if (++frames >= 10)
        pitch = 0;
}
// Samples only exist in one short block on the device. Nothing goes over USB or BLE.
static void measure(const int16_t *samples)
{
    static int low;
    static uint32_t last;
    int peak = 0, cross = 0;
    float sum = 0;
    for (int i = 0; i < 320; i++) {
        int v = abs(samples[i]);
        if (v > peak)
            peak = v;
        if (i && (samples[i] < 0) != (samples[i - 1] < 0))
            cross++;
        sum += (float)v * v;
    }
    app.peak = peak;
    app.db = (int)LV_CLAMP(0.f, 94.f + 10.f * log10f((sum / 320 + 1) / 1073741824.f), 110.f);
    low = peak > 2400 && cross < 44 ? low + 1 : 0;
    uint32_t now = now_ms();
    if (app.page != HOME || app.dark || now - last < 2400)
        return;
    if (low >= 9 && app.prefs.breath) {
        react(&app.pet, MOOD_SNEEZE, 2300, now);
        last = now;
        low = 0;
        chirp(825);
    } else if (peak > 21000 && cross > 50 && app.prefs.noise) {
        react(&app.pet, MOOD_SHOCKED, 2150, now);
        last = now;
        chirp(1100);
    }
}
static void work(void *unused)
{
    static int16_t data[320];
    esp_codec_dev_handle_t speaker = bsp_audio_codec_speaker_init();
    esp_codec_dev_handle_t mic = bsp_audio_codec_microphone_init();
    esp_codec_dev_sample_info_t fmt = {.sample_rate = 16000, .channel = 1, .bits_per_sample = 16};
    bool output = false, input = false;
    for (;;) {
        lock();
        bool play = pitch && !app.dark && app.prefs.sound && !app.prefs.quiet;
        if (play)
            generate(data);
        else
            pitch = 0;
        bool listen = !play && !app.dark &&
                      (app.page == SOUND || (app.page == HOME && (app.prefs.breath || app.prefs.noise) &&
                                             !eco(app.prefs, app.pct)));
        unlock();
        if (input && !listen) {
            esp_codec_dev_close(mic);
            input = false;
        }
        if (!listen && !play) {
            if (ulTaskNotifyTake(pdTRUE, output ? pdMS_TO_TICKS(160) : portMAX_DELAY))
                continue;
            if (output) {
                esp_codec_dev_close(speaker);
                output = false;
            }
            continue;
        }
        if (!output && speaker && esp_codec_dev_open(speaker, &fmt) == ESP_CODEC_DEV_OK) {
            esp_codec_dev_set_out_vol(speaker, 60);
            output = true;
        }
        if (listen && mic && !input && esp_codec_dev_open(mic, &fmt) == ESP_CODEC_DEV_OK) {
            esp_codec_dev_set_in_gain(mic, 24);
            input = true;
        }
        if (listen && input && esp_codec_dev_read(mic, data, sizeof data) == ESP_CODEC_DEV_OK) {
            lock();
            measure(data);
            unlock();
        } else if (play && output)
            esp_codec_dev_write(speaker, data, sizeof data);
        else
            vTaskDelay(pdMS_TO_TICKS(40));
    }
}
void audio_start(void)
{
    xTaskCreatePinnedToCore(work, "audio", 6144, NULL, 5, &task, 0);
}
