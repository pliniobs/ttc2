/*
 * file_operations.h
 *
 *  Created on: Jul 14, 2026
 *      Author: pliniobs
 */

#ifndef APP_TASKS_FILE_OPERATIONS_H_
#define APP_TASKS_FILE_OPERATIONS_H_

#include "lfs.h"

/**
 * \brief File access return codes.
 */
typedef enum
{
    DATA_LOG_OK = 0,
    DATA_LOG_ERROR = 1,
    DATA_LOG_ERROR_NULL_POINTER = 2,
    DATA_LOG_ERROR_FILE_SYSTEM = 3
} data_log_err_t;

/**
 * @brief Appends data to the end of a file using LittleFS.
 *
 * The function creates the file if it does not exist.
 *
 * @param lfs        Pointer to the LittleFS instance.
 * @param filename   File name/path.
 * @param data       Pointer to the data buffer to be written.
 * @param size       Number of bytes to append.
 *
 * @return DATA_LOG_CIMATELITE_OK if successful, otherwise DATA_LOG_CIMATELITE_ERROR.
 */
data_log_err_t fs_append_bytes(lfs_t *lfs,
                                const char *filename,
                                const uint8_t *data,
                                size_t size);
/**
 * @brief Reads a specified number of bytes from a file using LittleFS.
 *
 * @param lfs        Pointer to the LittleFS instance.
 * @param filename   File name/path.
 * @param out_data   Output buffer for the read data.
 * @param size       Number of bytes to read.
 * @param offset     Starting offset inside the file. This is the index of the log entry to read, not the byte offset. The actual byte offset is calculated as (offset * size).
 *
 * @return DATA_LOG_CIMATELITE_OK if successful, otherwise DATA_LOG_CIMATELITE_ERROR.
 *
 */
data_log_err_t fs_read_bytes(lfs_t *lfs,
                              const char *filename,
                              uint8_t *out_data,
                              size_t size,
                              lfs_soff_t offset);


/**
 * @brief Returns the number of log entries stored in a file.
 *
 * The function assumes that:
 * - Each log entry has a fixed size
 * - The file contains only log entries of the same type
 *
 * @param lfs              Pointer to the LittleFS instance.
 * @param filename         File name/path.
 * @param entry_size       Size of each log entry structure in bytes.
 * @param entry_count      Pointer to output variable for the entry count.
 *
 * @return DATA_LOG_CIMATELITE_OK if successful, otherwise DATA_LOG_CIMATELITE_ERROR.
 *
 */

data_log_err_t fs_get_log_entry_count(lfs_t *lfs, const char *filename, size_t entry_size, uint32_t *entry_count);

/**
 * @brief Clears the contents of a file without deleting it.
 *
 * The file remains present in the filesystem after this operation.
 *
 * @param lfs        Pointer to the LittleFS instance.
 * @param filename   File name/path.
 *
 *
 * @return DATA_LOG_CIMATELITE_OK if successful, otherwise DATA_LOG_CIMATELITE_ERROR.
 *
 */
data_log_err_t fs_clear_file(lfs_t *lfs, const char *filename);

#endif /* APP_TASKS_FILE_OPERATIONS_H_ */
