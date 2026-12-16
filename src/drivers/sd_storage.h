#ifndef SD_STORAGE_H
#define SD_STORAGE_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Initialize SPI2 bus and mount FAT32 filesystem on the MicroSD card.
 *
 * @return true if SPI2 and FAT32 mounted successfully, false on error.
 */
bool sd_storage_init(void);

/**
 * @brief Acquire exclusive access to the MicroSD filesystem via FreeRTOS mutex.
 *
 * @param timeout_ms Maximum time to wait for the mutex in milliseconds.
 * @return true if the lock was acquired, false on timeout or uninitialized mutex.
 */
bool sd_storage_lock(uint32_t timeout_ms);

/**
 * @brief Release exclusive access to the MicroSD filesystem.
 */
void sd_storage_unlock(void);

#endif // SD_STORAGE_H
