#include "drivers/sd_storage.h"

#include "config/audio_config.h"
#include "config/board_pins.h"

#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdmmc_cmd.h"

static sdmmc_card_t *sd_card = NULL;
static SemaphoreHandle_t sd_mutex = NULL;
static bool is_mounted = false;

bool sd_storage_init(void)
{
    if (is_mounted) {
        return true;
    }

    if (sd_mutex == NULL) {
        sd_mutex = xSemaphoreCreateMutex();
        if (sd_mutex == NULL) {
            return false;
        }
    }

    // Initialize SPI2 bus with automatic DMA channel for non-blocking sector transfers
    spi_bus_config_t bus_config = {
        .mosi_io_num = PIN_SD_MOSI,
        .miso_io_num = PIN_SD_MISO,
        .sclk_io_num = PIN_SD_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4096,
    };

    if (spi_bus_initialize(SPI2_HOST, &bus_config, SDSPI_DEFAULT_DMA) != ESP_OK) {
        return false;
    }

    sdmmc_host_t host_config = SDSPI_HOST_DEFAULT();
    host_config.slot = SPI2_HOST;
    host_config.max_freq_khz = SD_SPI_MAX_FREQ_KHZ;

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = PIN_SD_CS;
    slot_config.host_id = (spi_host_device_t)host_config.slot;

    // Mount FAT32 filesystem from physical SPI SD card onto VFS path ("/sdcard")
    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = SD_MAX_OPEN_FILES,
        .allocation_unit_size = 16 * 1024,
    };

    if (esp_vfs_fat_sdspi_mount(SD_MOUNT_POINT, &host_config, &slot_config, &mount_config, &sd_card) != ESP_OK) {
        spi_bus_free(SPI2_HOST);
        return false;
    }

    is_mounted = true;
    return true;
}

bool sd_storage_lock(uint32_t timeout_ms)
{
    if (sd_mutex == NULL) {
        return false;
    }
    return (xSemaphoreTake(sd_mutex, pdMS_TO_TICKS(timeout_ms)) == pdTRUE);
}

void sd_storage_unlock(void)
{
    if (sd_mutex != NULL) {
        xSemaphoreGive(sd_mutex);
    }
}

bool sd_storage_is_accessible(void)
{
    if (!is_mounted || sd_card == NULL) {
        return false;
    }
    return (sdmmc_get_status(sd_card) == ESP_OK);
}
