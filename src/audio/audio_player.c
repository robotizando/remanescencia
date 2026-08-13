#include "audio/audio_player.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "audio/adpcm.h"
#include "driver/i2s_pdm.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "audio";

#define WAV_FORMAT_IMA_ADPCM  0x0011
#define SILENCE_MS            50

static i2s_chan_handle_t s_tx_chan;
static TaskHandle_t      s_task;
static volatile bool     s_playing;
static volatile bool     s_restart;

typedef struct {
    uint16_t format;
    uint16_t channels;
    uint32_t sample_rate;
    uint16_t block_align;
    uint32_t data_offset;
    uint32_t data_len;
} wav_info_t;

/* ------------------------------------------------------------------ */
/* WAV                                                                 */
/* ------------------------------------------------------------------ */

static inline uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Percorre os chunks do RIFF ate' achar "fmt " e "data". */
static bool parse_wav(FILE *f, wav_info_t *info)
{
    uint8_t hdr[12];
    if (fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr)) {
        return false;
    }
    if (memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0) {
        ESP_LOGE(TAG, "arquivo nao e' um WAV");
        return false;
    }

    bool have_fmt = false;
    uint8_t chunk[8];

    while (fread(chunk, 1, sizeof(chunk), f) == sizeof(chunk)) {
        const uint32_t size = le32(chunk + 4);
        const long body = ftell(f);

        if (memcmp(chunk, "fmt ", 4) == 0) {
            uint8_t fmt[20];
            const size_t want = (size < sizeof(fmt)) ? size : sizeof(fmt);
            if (fread(fmt, 1, want, f) != want) {
                return false;
            }
            info->format      = le16(fmt + 0);
            info->channels    = le16(fmt + 2);
            info->sample_rate = le32(fmt + 4);
            info->block_align = le16(fmt + 12);
            have_fmt = true;
        } else if (memcmp(chunk, "data", 4) == 0) {
            info->data_offset = (uint32_t)body;
            info->data_len    = size;
            return have_fmt;
        }

        /* Chunks sao alinhados em 2 bytes. */
        if (fseek(f, body + size + (size & 1), SEEK_SET) != 0) {
            return false;
        }
    }
    return false;
}

/* ------------------------------------------------------------------ */
/* Reproducao                                                          */
/* ------------------------------------------------------------------ */

/* Volume + fade nas pontas, para o alto-falante nao dar estalo ao entrar
 * e sair do silencio. */
static void apply_gain(int16_t *pcm, size_t n, uint32_t pos, uint32_t total, uint32_t fade)
{
    for (size_t i = 0; i < n; i++) {
        int32_t s = ((int32_t)pcm[i] * AUDIO_VOLUME_PERCENT) / 100;
        const uint32_t p = pos + i;

        if (fade > 0) {
            if (p < fade) {
                s = (s * (int32_t)p) / (int32_t)fade;
            } else if (total > fade && p > total - fade) {
                const uint32_t left = (p >= total) ? 0 : (total - p);
                s = (s * (int32_t)left) / (int32_t)fade;
            }
        }
        pcm[i] = (int16_t)s;
    }
}

static void write_silence(uint32_t sample_rate)
{
    const size_t samples = (sample_rate * SILENCE_MS) / 1000;
    int16_t quiet[128] = {0};
    size_t written;

    for (size_t done = 0; done < samples; done += 128) {
        i2s_channel_write(s_tx_chan, quiet, sizeof(quiet), &written, pdMS_TO_TICKS(200));
    }
}

static void play_once(void)
{
    FILE *f = fopen(AUDIO_FILE_PATH, "rb");
    if (!f) {
        ESP_LOGE(TAG, "nao achei %s - rode tools/make_audio.sh e grave o filesystem",
                 AUDIO_FILE_PATH);
        return;
    }

    wav_info_t wav = {0};
    if (!parse_wav(f, &wav)) {
        ESP_LOGE(TAG, "cabecalho WAV invalido");
        fclose(f);
        return;
    }
    if (wav.format != WAV_FORMAT_IMA_ADPCM || wav.channels != 1 || wav.block_align < 8) {
        ESP_LOGE(TAG, "esperava IMA ADPCM mono (formato=0x%04x, canais=%u)",
                 wav.format, wav.channels);
        fclose(f);
        return;
    }

    const size_t block_size  = wav.block_align;
    const size_t max_samples = (block_size - 4) * 2 + 1;

    uint8_t *block = malloc(block_size);
    int16_t *pcm   = malloc(max_samples * sizeof(int16_t));
    if (!block || !pcm) {
        ESP_LOGE(TAG, "sem memoria para os buffers de audio");
        free(block);
        free(pcm);
        fclose(f);
        return;
    }

    /* Se a musica foi gerada com outra taxa, acompanha o arquivo. */
    if (wav.sample_rate != AUDIO_SAMPLE_RATE_HZ) {
        ESP_LOGW(TAG, "arquivo em %u Hz, reconfigurando o I2S", (unsigned)wav.sample_rate);
        /* Mesma macro de clock usada em audio_player_init(). */
        i2s_pdm_tx_clk_config_t clk_cfg = I2S_PDM_TX_CLK_DEFAULT_CONFIG(wav.sample_rate);
        i2s_channel_reconfig_pdm_tx_clock(s_tx_chan, &clk_cfg);
    }

    const uint32_t total_samples = (wav.data_len / block_size) * max_samples;
    const uint32_t fade_samples  = (AUDIO_FADE_MS * wav.sample_rate) / 1000;

    ESP_LOGI(TAG, "tocando %s: %u Hz, ~%u s",
             AUDIO_FILE_PATH, (unsigned)wav.sample_rate,
             (unsigned)(total_samples / (wav.sample_rate ? wav.sample_rate : 1)));

    /* Sem ESP_ERROR_CHECK aqui: isto roda toda vez que um visitante aperta
     * o botao, e derrubar a instalacao inteira por causa do audio seria
     * pior que ficar sem musica. */
    esp_err_t err = i2s_channel_enable(s_tx_chan);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2s_channel_enable falhou: %s", esp_err_to_name(err));
        free(block);
        free(pcm);
        fclose(f);
        return;
    }

    fseek(f, wav.data_offset, SEEK_SET);

    uint32_t remaining   = wav.data_len;
    uint32_t sample_pos  = 0;

    while (remaining > 0 && !s_restart) {
        const size_t want = (remaining < block_size) ? remaining : block_size;
        const size_t got  = fread(block, 1, want, f);
        if (got < 4) {
            break;
        }
        remaining -= got;

        const size_t n = adpcm_decode_block(block, got, pcm, max_samples);
        apply_gain(pcm, n, sample_pos, total_samples, fade_samples);
        sample_pos += n;

        size_t written = 0;
        if (i2s_channel_write(s_tx_chan, pcm, n * sizeof(int16_t), &written,
                              pdMS_TO_TICKS(1000)) != ESP_OK) {
            ESP_LOGW(TAG, "timeout escrevendo no I2S");
            break;
        }
    }

    write_silence(wav.sample_rate);
    ESP_ERROR_CHECK_WITHOUT_ABORT(i2s_channel_disable(s_tx_chan));

    free(block);
    free(pcm);
    fclose(f);

    ESP_LOGI(TAG, "%s", s_restart ? "reiniciando a musica" : "musica terminou");
}

static void audio_task(void *arg)
{
    (void)arg;

    while (1) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        s_playing = true;
        do {
            s_restart = false;
            play_once();
        } while (s_restart);
        s_playing = false;
        s_restart = false;
    }
}

/* ------------------------------------------------------------------ */
/* API publica                                                         */
/* ------------------------------------------------------------------ */

esp_err_t audio_player_init(void)
{
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num  = 4;
    chan_cfg.dma_frame_num = 512;
    chan_cfg.auto_clear    = true;   /* zera o DMA no fim, evita ruido residual */

    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &s_tx_chan, NULL));

    /* Slot em _DAC_, clock NAO. As duas metades vem de macros diferentes de
     * proposito:
     *
     * - slot: I2S_PDM_TX_SLOT_DEFAULT_CONFIG usa line_mode
     *   I2S_PDM_TX_ONE_LINE_CODEC, que joga os slots esquerdo e direito
     *   INTERCALADOS no mesmo fio, contando com um receptor PDM que use o
     *   clock para separa'-los. Aqui o "receptor" e' um filtro RC, que so'
     *   integra o que chega: com os dois slots misturados o som sai
     *   distorcido. I2S_PDM_TX_ONE_LINE_DAC poe um slot so' na linha e
     *   ainda liga o passa-alta (hp_en, corte em 35,5 Hz), que tira o nivel
     *   DC antes do amplificador.
     *
     * - clock: a macro _CLK_DAC_ usa fs = taxa/100, ou seja fp/fs = 6, fora
     *   do que o proprio driver espera ("mostly should be 1 or 2", ver
     *   i2s_pdm_tx_calculate_clock em i2s_pdm.c). Na pratica a musica saiu
     *   lenta. Com a macro normal, fs = 480 e fp/fs = 2, e a velocidade
     *   fica certa. Pelo HAL, Fpdm = 64*Fpcm*fp/fs = 2,048 MHz - o filtro
     *   RC de dois polos em ~16 kHz corta isso de sobra. */
    i2s_pdm_tx_config_t pdm_cfg = {
        .clk_cfg  = I2S_PDM_TX_CLK_DEFAULT_CONFIG(AUDIO_SAMPLE_RATE_HZ),
        .slot_cfg = I2S_PDM_TX_SLOT_DAC_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            /* Em modo DAC de uma linha nao ha' clock nenhum para emitir:
             * o audio sai por um pino so'. */
            .clk  = I2S_GPIO_UNUSED,
            .dout = PIN_AUDIO_PDM_DOUT,
#if SOC_I2S_PDM_MAX_TX_LINES > 1
            .dout2 = I2S_GPIO_UNUSED,
#endif
            .invert_flags = { .clk_inv = false },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_pdm_tx_mode(s_tx_chan, &pdm_cfg));

    /* O canal so' e' habilitado durante a reproducao: fora disso o pino
     * fica parado e o amplificador em silencio. */

    if (xTaskCreate(audio_task, "audio", 4096, NULL, 4, &s_task) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "PDM-TX pronto no GPIO %d (%d Hz)",
             PIN_AUDIO_PDM_DOUT, AUDIO_SAMPLE_RATE_HZ);
    return ESP_OK;
}

void audio_player_play(void)
{
    if (!s_task) {
        return;
    }
    if (s_playing) {
        s_restart = true;      /* a task percebe no proximo bloco */
    } else {
        xTaskNotifyGive(s_task);
    }
}

bool audio_player_is_playing(void)
{
    return s_playing;
}
