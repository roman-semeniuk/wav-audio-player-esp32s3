#ifndef RTOS_TASKS_H
#define RTOS_TASKS_H

#include <stdbool.h>

/**
 * @brief Allocate DMA-capable SRAM audio buffer pool and launch all RTOS tasks.
 *
 * Pre-allocates all playback buffers via heap_caps_malloc(MALLOC_CAP_DMA) so
 * zero dynamic heap allocations occur during real-time WAV streaming, then
 * starts sd_reader_task (Core 0), i2s_dma_task (Core 1), and ui_task (Core 0).
 *
 * @return true if DMA buffers, queues, and tasks started successfully, false on error.
 */
bool rtos_tasks_start(void);

#endif // RTOS_TASKS_H
