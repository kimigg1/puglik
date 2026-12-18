#include "app.h"
#include "bsp/esp-bsp.h"
#include "esp_codec_dev.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>
#include <string.h>

static TaskHandle_t task;
static uint8_t *stream;
static unsigned size, cursor;
static bool sealed, playing;
static int tone;
static unsigned phase;
static const unsigned capacity = 320000;

static int hex(char v)
{
    if (v >= '0' && v <= '9')
        return v - '0';
    if (v >= 'a' && v <= 'f')
        return v - 'a' + 10;
    return -1;
}
bool audio_busy(void)
{
    return stream != NULL;
}
void audio_stop_live(void)
{
    free(stream);
    stream = NULL;
    cursor = size = 0;
    sealed = playing = false;
}
bool audio_chunk(const char *data, unsigned at, unsigned *ack)
{
    *ack = size;
    size_t n = strlen(data);
    if (!n || (n & 1) || n > 896 || at > size || n / 2 > capacity - at || sealed)
        return false;
    if (at < size)
        return at + n / 2 == size;
    if (!stream)
        stream = heap_caps_malloc(capacity, MALLOC_CAP_SPIRAM);
    if (!stream)
        return false;
    for (int i = 0; i < n; i += 2) {
        int a = hex(data[i]), b = hex(data[i + 1]);
        if (a < 0 || b < 0)
            return false;
        stream[size + i / 2] = (a << 4) | b;
    }
    *ack = size += n / 2;
    app.audio_bytes += n / 2;
    if (size - cursor >= 4096)
        playing = true;
    if (task && playing)
        xTaskNotifyGive(task);
    return true;
}
void audio_commit(void)
{
    if (!stream || cursor == size) {
        audio_stop_live();
        return;
    }
    sealed = playing = true;
    if (task)
        xTaskNotifyGive(task);
}
void chirp(int pitch)
{
    if (!app.prefs.sound || app.prefs.quiet || chat_recording() || stream || !task)
        return;
    tone = pitch;
    phase = 0;
    xTaskNotifyGive(task);
}
static bool synth(int16_t *buf)
{
    if (playing && !sealed && size - cursor < 320)
        playing = false;
    if (playing) {
        for (int i = 0; i < 320; i++) {
            if (cursor >= size) {
                buf[i] = 0;
                continue;
            }
            unsigned u = 255 - stream[cursor++];
            int val = (((u & 15) * 8 + 132) << ((u >> 4) & 7)) - 132;
            buf[i] = (u & 128) ? -val : val;
        }
        if (sealed && size == cursor)
            audio_stop_live();
        return true;
    }
    if (!tone)
        return false;
    for (int i = 0; i < 320; i++, phase++) {
        float t = phase / 16000.f;
        buf[i] = (int16_t)(3200 * sinf(6.283185f * (tone * t + 420 * t * t)) * sinf(3.141593f * t / .16f));
    }
    if (phase >= 2560)
        tone = 0;
    return true;
}
static void work(void *arg)
{
    static int16_t block[320];
    esp_codec_dev_handle_t speaker = bsp_audio_codec_speaker_init();
    esp_codec_dev_handle_t mic = bsp_audio_codec_microphone_init();
    esp_codec_dev_sample_info_t fmt = {.sample_rate = 16000, .channel = 1, .bits_per_sample = 16};
    bool output = false, input = false;
    for (;;) {
        lock();
        bool rec = chat_recording();
        bool monitor = app.page == SOUND && !app.dark;
        bool listen = rec || monitor;
        bool play = !listen && synth(block);
        if (listen)
            tone = 0;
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
        if (listen && input && esp_codec_dev_read(mic, block, sizeof block) == ESP_CODEC_DEV_OK) {
            lock();
            if (rec && chat_recording())
                chat_audio(block, 320);
            if (monitor) {
                int peak = 0;
                for (int i = 0; i < 320; i++)
                    if (abs(block[i]) > peak)
                        peak = abs(block[i]);
                app.peak = peak;
            }
            unlock();
        } else if (play && output)
            esp_codec_dev_write(speaker, block, sizeof block);
        else
            vTaskDelay(pdMS_TO_TICKS(30));
    }
}
void audio_notify(void)
{
    if (task)
        xTaskNotifyGive(task);
}
void audio_start(void)
{
    xTaskCreatePinnedToCore(work, "audio", 5120, NULL, 5, &task, 0);
}
