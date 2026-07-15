/*
 * data_log.c
 * 
 * Copyright The OBDH 2.0 Contributors.
 * 
 * This file is part of OBDH 2.0.
 * 
 * OBDH 2.0 is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * OBDH 2.0 is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with OBDH 2.0. If not, see <http:/\/www.gnu.org/licenses/>.
 * 
 */

/**
 * \brief Data log task implementation.
 * 
 * \author Gabriel Mariano Marcelino <gabriel.mm8@gmail.com>
 * \author Carlos Augusto Porto Freitas <carlos.portof@hotmail.com>
 * 
 * \version 1.0.0
 * 
 * \date 2021/05/24
 * 
 * \addtogroup data_log
 * \{
 */

#include <stdint.h>
#include <string.h>

#include <system/sys_log/sys_log.h>
#include <devices/media/media.h>
#include <structs/satellite.h>
#include <utils/mem_mng.h>

#include "data_log.h"
#include "startup.h"
#include "lfs.h"
#include "drivers/mt25q/mt25q.h"
#include <app/structs/satellite.h>
#include "semphr.h"
#include "file_operations.h"

xTaskHandle xTaskDataLogHandle;
SemaphoreHandle_t xSemaphore_File_System_Access = NULL;
// Read a region in a block. Negative error codes are propagated
// to the user.
int _flash_read(const struct lfs_config *c, lfs_block_t block, lfs_off_t off,
                void *buffer, lfs_size_t size)
{
    return (mt25q_read((block * c->block_size + off), (uint8_t*) buffer, size));
}
// Program a region in a block. The block must have previously
// been erased. Negative error codes are propagated to the user.
// May return LFS_ERR_CORRUPT if the block should be considered bad.
int _flash_write(const struct lfs_config *c, lfs_block_t block, lfs_off_t off,
                 const void *buffer, lfs_size_t size)
{
    return (mt25q_write((block * c->block_size + off), (uint8_t*) buffer, size));
}
// Erase a block. A block must be erased before being programmed.
// The state of an erased block is undefined. Negative error codes
// are propagated to the user.
// May return LFS_ERR_CORRUPT if the block should be considered bad.
int _flash_erase(const struct lfs_config *c, lfs_block_t block)
{
    return (mt25q_4K_sector_erase((block * c->block_size)));
}
// Sync the state of the underlying block device. Negative error codes
// are propagated to the user.
int _flash_sync(const struct lfs_config *c)
{
    (void) c;
    return 0;
}

// variables used by the filesystem
lfs_t lfs;
lfs_file_t file;
const struct lfs_config cfg = {
                               // block device operations
                               .read = _flash_read,
                               .prog = _flash_write, .erase = _flash_erase,
                               .sync = _flash_sync,

                               // block device configuration
                               .read_size = 32, .prog_size = 32, .block_size = 4096, .block_count =
                                       32768,
                                       .cache_size = 32, .lookahead_size = 8, .block_cycles = 500, };

/**
 * @brief Data log task main loop.
 *
 * This FreeRTOS task is responsible for initializing the LittleFS
 * filesystem on NOR flash, maintaining the boot counter file and
 * periodically saving telemetry data to flash.
 *
 * @param p Unused task parameter (pointer passed by FreeRTOS at task create).
 */
void vTaskDataLog(void *p)
{
    data_log_err_t file_op_return;
    (void) p;
    /* Wait startup task to finish */
    (void) xEventGroupWaitBits(task_startup_status, TASK_STARTUP_DONE, pdFALSE,
                               pdTRUE,
                               pdMS_TO_TICKS(TASK_DATA_LOG_INIT_TIMEOUT_MS));

    /* Wait 5 minutes before saving data for the first time */
    // vTaskDelay(pdMS_TO_TICKS(TASK_DATA_LOG_INITIAL_DELAY_MS));
    media_info_t nor_info = media_get_info(MEDIA_NOR);

    // uint8_t page_buf[256] = {0};

    int err = lfs_mount(&lfs, &cfg);

    // reformat if we can't mount the filesystem
    // this should only happen on the first boot
    if (err)
    {
        sys_log_print_event_from_module(
                SYS_LOG_INFO, TASK_DATA_LOG_NAME,
                "Error mounting NOR to littlefs. Formatting...");
        sys_log_new_line();
        err = lfs_format(&lfs, &cfg);
        if (err == 0)
        {
            err = lfs_mount(&lfs, &cfg);
        }
        else
        {
            sys_log_print_event_from_module(
                    SYS_LOG_INFO, TASK_DATA_LOG_NAME,
                    "Error formatting NOR to littlefs...");
            sys_log_new_line();
        }
    }

    //    if(xTaskDataLog_Initialize_Cimatelite_Log() != DATA_LOG_OK){
    //        /* Print the error */
    //        sys_log_print_event_from_module(SYS_LOG_INFO, TASK_DATA_LOG_NAME, "Error initializing CIMATELITE log file...");
    //        sys_log_new_line();
    //
    //    }

    TickType_t last_cycle = xTaskGetTickCount();

    while (1)
    {
        sys_log_print_event_from_module(SYS_LOG_INFO, TASK_DATA_LOG_NAME,
                                        "Saving data to flash memory...");
        sys_log_new_line();

        /* Update OBDH timestamp atomically */
        taskENTER_CRITICAL();
        sat_data_buf.obdh.timestamp = system_get_time();
        taskEXIT_CRITICAL();


        /* OBDH data */
        file_op_return = fs_append_bytes(&lfs, TASK_DATA_LOG_OBDH_LOG_FILE_NAME,
                                         (void*) &sat_data_buf.obdh,
                                         sizeof(obdh_telemetry_t));
        if (file_op_return != DATA_LOG_OK)
        {
            sys_log_print_event_from_module(
                    SYS_LOG_INFO, TASK_DATA_LOG_NAME,
                    "Writing to OBDH file, flash page number: ");
            sys_log_print_hex(sat_data_buf.obdh.data.media.last_page_obdh_data);
            sys_log_new_line();
        }
        else
        {
            sys_log_print_event_from_module(
                    SYS_LOG_ERROR, TASK_DATA_LOG_NAME,
                    "Error writing the OBDH data to the flash memory!");
            sys_log_new_line();
        }
        /* OBDH data END */

        /* EPS data */
        file_op_return = fs_append_bytes(&lfs, TASK_DATA_LOG_EPS_LOG_FILE_NAME, (void*)&sat_data_buf.eps, sizeof(eps_telemetry_t));
        if (file_op_return != DATA_LOG_OK)
        {
            sys_log_print_event_from_module(SYS_LOG_INFO, TASK_DATA_LOG_NAME, "Writing to EPS file: ");
            sys_log_new_line();
        }
        else
        {
            sys_log_print_event_from_module(SYS_LOG_ERROR, TASK_DATA_LOG_NAME, "Error writing the EPS data to the flash memory!");
            sys_log_new_line();
        }
        /* EPS data END */

        /* TTC 0 data */
        file_op_return = fs_append_bytes(&lfs, TASK_DATA_LOG_TTC0_LOG_FILE_NAME, (void*)&sat_data_buf.ttc_0, sizeof(ttc_telemetry_t));
        if (file_op_return != DATA_LOG_OK)
        {
            sys_log_print_event_from_module(SYS_LOG_INFO, TASK_DATA_LOG_NAME,"Writing to TTC0 file: ");
            sys_log_new_line();
        }
        else
        {
            sys_log_print_event_from_module(SYS_LOG_ERROR, TASK_DATA_LOG_NAME,"Error writing the TTC0 data to the flash memory!");
            sys_log_new_line();
        }
        /* TTC 0 data END*/

        /* TTC 1 data */
        file_op_return = fs_append_bytes(&lfs, TASK_DATA_LOG_TTC1_LOG_FILE_NAME, (void*)&sat_data_buf.ttc_1, sizeof(ttc_telemetry_t));
        if (file_op_return != DATA_LOG_OK)
        {
            sys_log_print_event_from_module(SYS_LOG_INFO, TASK_DATA_LOG_NAME,"Writing to TTC1 file: ");
            sys_log_new_line();
        }
        else
        {
            sys_log_print_event_from_module(SYS_LOG_ERROR, TASK_DATA_LOG_NAME,"Error writing the TTC1 data to the flash memory!");
            sys_log_new_line();
        }
        /* TTC 1 data END */

        /* Antenna data */
        file_op_return = fs_append_bytes(&lfs, TASK_DATA_LOG_ANTENA_LOG_FILE_NAME, (void*)&sat_data_buf.antenna, sizeof(antenna_telemetry_t));
        if (file_op_return != DATA_LOG_OK)
        {
            sys_log_print_event_from_module(SYS_LOG_INFO, TASK_DATA_LOG_NAME,"Writing to Antena file: ");
            sys_log_new_line();
        }
        else
        {
            sys_log_print_event_from_module(SYS_LOG_ERROR, TASK_DATA_LOG_NAME,"Error writing the Antena data to the flash memory!");
            sys_log_new_line();
        }
        /* Antenna data END */

        /* EDC data */
        file_op_return = fs_append_bytes(&lfs, TASK_DATA_LOG_EDC_LOG_FILE_NAME, (void*)sat_data_buf.state.c_edc, sizeof(payload_telemetry_t));
        if (file_op_return != DATA_LOG_OK)
        {
            sys_log_print_event_from_module(SYS_LOG_INFO, TASK_DATA_LOG_NAME,"Writing to EDC file: ");
            sys_log_new_line();
        }
        else
        {
            sys_log_print_event_from_module(SYS_LOG_ERROR, TASK_DATA_LOG_NAME,"Error writing the EDC data to the flash memory!");
            sys_log_new_line();
        }
        /* EDC data */


        /* Payload-X data */
        file_op_return = fs_append_bytes(&lfs, TASK_DATA_LOG_PAYLOADX_LOG_FILE_NAME, (void*)&sat_data_buf.payload_x, sizeof(payload_telemetry_t));
        if (file_op_return != DATA_LOG_OK)
        {
            sys_log_print_event_from_module(SYS_LOG_INFO, TASK_DATA_LOG_NAME,"Writing to Payload X file: ");
            sys_log_new_line();
        }
        else
        {
            sys_log_print_event_from_module(SYS_LOG_ERROR, TASK_DATA_LOG_NAME,"Error writing the Payload X data to the flash memory!");
            sys_log_new_line();
        }
        /* Payload-X data END */

        /* CIMATELITE Data */
        file_op_return = fs_append_bytes(&lfs, TASK_DATA_LOG_CIMATELITE_LOG_FILE_NAME, (void*) &sat_data_buf.cimatelite, sizeof(cimatelite_telemetry_t));
        if (file_op_return != DATA_LOG_OK)
        {
            sys_log_print_event_from_module(SYS_LOG_INFO, TASK_DATA_LOG_NAME,"Writing to Cimatelite file: ");
            sys_log_new_line();
        }
        else
        {
            sys_log_print_event_from_module(SYS_LOG_ERROR, TASK_DATA_LOG_NAME,"Error writing the Cimatelite data to the flash memory!");
            sys_log_new_line();
        }
        /* CIMATELITE Data END */

        vTaskDelayUntil(&last_cycle, pdMS_TO_TICKS(TASK_DATA_LOG_PERIOD_MS));
    }
}
/** \} End of file_system group */
