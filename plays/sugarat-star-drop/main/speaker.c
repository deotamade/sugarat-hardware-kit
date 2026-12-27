#include "sugarat_platform.h"
/** One process-lifetime speaker worker. The UI never waits for I2S. */
#include "sound.h"
#include "board_pins.h"
#include "sdgoods_audio.h"
#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

static QueueHandle_t pending;
static i2s_chan_handle_t tx;

static void amp(bool on)
{
    gpio_set_level(BOARD_AUDIO_PA_EN_GPIO,
        on ? BOARD_AUDIO_PA_EN_ACTIVE_LEVEL : !BOARD_AUDIO_PA_EN_ACTIVE_LEVEL);
}

static void worker(void *arg)
{
    (void)arg;
    Voice voice={0};
    int16_t mono[BLOCK],stereo[BLOCK*2];
    int drain=0;
    for (;;) {
        Sound next;
        if (xQueueReceive(pending,&next,drain?0:portMAX_DELAY)==pdTRUE) {
            if (next>=voice.effect || next==PAUSE || next==RESUME || next==START)
                voice=(Voice){next,0};
        }
        int volume=sugarat_bsp_audio_get_volume();
        if (voice.effect) {
            amp(volume>0);
            drain=5;
        }
        synth(&voice,mono,volume);
        for (int i=0;i<BLOCK;i++) stereo[2*i]=stereo[2*i+1]=mono[i];
        size_t written=0;
        esp_err_t err=i2s_channel_write(tx,stereo,sizeof stereo,&written,100);
        if (err!=ESP_OK || written!=sizeof stereo) {
            amp(false);
            ESP_LOGE("star_drop","I2S write failed (%s, %u bytes)",esp_err_to_name(err),(unsigned)written);
            voice=(Voice){0};
            drain=0;
            vTaskDelay(pdMS_TO_TICKS(100));
        } else if (!voice.effect && drain && --drain==0) amp(false);
    }
}

void speaker_start(void)
{
    gpio_config_t pa={.pin_bit_mask=1ULL<<BOARD_AUDIO_PA_EN_GPIO,.mode=GPIO_MODE_INPUT_OUTPUT};
    esp_err_t err=gpio_config(&pa);
    if (err!=ESP_OK) goto fail;
    amp(false);
    i2s_chan_config_t chan=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
    chan.auto_clear=true;
    chan.dma_desc_num=4;
    chan.dma_frame_num=BLOCK;
    err=i2s_new_channel(&chan,&tx,NULL);
    if (err!=ESP_OK) goto fail;
    i2s_std_config_t cfg={
        .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(RATE),
        .slot_cfg=I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO),
        .gpio_cfg={.mclk=BOARD_SPK_I2S_GPIO_MCLK,.bclk=BOARD_SPK_I2S_GPIO_BCLK,
            .ws=BOARD_SPK_I2S_GPIO_WS,.dout=BOARD_SPK_I2S_GPIO_DOUT,.din=GPIO_NUM_NC}
    };
    cfg.clk_cfg.mclk_multiple=I2S_MCLK_MULTIPLE_384;
    err=i2s_channel_init_std_mode(tx,&cfg);
    if (err!=ESP_OK) goto fail;
    err=i2s_channel_enable(tx);
    if (err!=ESP_OK) goto fail;
    pending=xQueueCreate(1,sizeof(Sound));
    if (pending && xTaskCreate(worker,"star_audio",4096,NULL,5,NULL)==pdPASS) return;
    if (pending) vQueueDelete(pending);
    pending=NULL;
    i2s_channel_disable(tx);
    err=ESP_ERR_NO_MEM;
fail:
    if (tx) i2s_del_channel(tx);
    ESP_LOGE("star_drop","Audio unavailable: %s",esp_err_to_name(err));
}

void speaker_play(Sound sound)
{
    if (pending && sound!=QUIET) xQueueOverwrite(pending,&sound);
}
