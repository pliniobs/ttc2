/*
 * file_operations.c
 *
 *  Created on: Jul 14, 2026
 *      Author: pliniobs
 */


#include "file_operations.h"
#include "lfs.h"

/**
 * @brief Reads a specified number of bytes from a file using LittleFS.
 *
 * @param lfs        Pointer to the LittleFS instance.
 * @param filename   File name/path.
 * @param out_data   Output buffer for the read data.
 * @param size       Number of bytes to read.
 * @param offset     Starting offset inside the file. This is the index of the log entry to read, not the byte offset. The actual byte offset is calculated as (offset * size).
 *
 * @return DATA_LOG_CIMATELITE_OK if successful, otherwise DATA_LOG_ERROR.
 *
 */
data_log_err_t fs_read_bytes(lfs_t *lfs, const char *filename, uint8_t *out_data, size_t size, lfs_soff_t offset) {
  int ret;
  lfs_file_t file;

  /* Basic parameter validation */
  if ((lfs == NULL) ||
      (filename == NULL) ||
      (out_data == NULL) ||
      (size == 0)) {
    return DATA_LOG_ERROR_NULL_POINTER;
  }

  /* Open the file in read-only mode */
  ret = lfs_file_open(lfs, &file, filename, LFS_O_RDONLY);
  if (ret < 0) {
    return DATA_LOG_ERROR;  // File open failed
  }

  /* Move file cursor to the requested offset */
  ret = lfs_file_seek(lfs, &file, offset * size, LFS_SEEK_SET);
  if (ret < 0) {
    lfs_file_close(lfs, &file);
    return DATA_LOG_ERROR;
  }

  /* Read data from the file */
  ret = lfs_file_read(lfs, &file, out_data, size);
  if (ret < 0) {
    lfs_file_close(lfs, &file);
    return DATA_LOG_ERROR;
  }

  /* Close the file */
  int close_ret = lfs_file_close(lfs, &file);
  if (close_ret < 0) {
    return DATA_LOG_ERROR;
  }

  return DATA_LOG_OK;
}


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
data_log_err_t fs_append_bytes(lfs_t *lfs,
                                const char *filename,
                                const uint8_t *data,
                                size_t size) {
  int ret;
  lfs_file_t file;

  /* Basic parameter validation */
  if ((lfs == NULL) ||
      (filename == NULL) ||
      (data == NULL)) {
    return DATA_LOG_ERROR_NULL_POINTER;
  }

  if (size == 0U) {
    return DATA_LOG_ERROR;
  }

  /*
   * Open file with:
   * - Write access
   * - Create if it does not exist
   * - Append mode enabled
   */
  ret = lfs_file_open(lfs,
                      &file,
                      filename,
                      LFS_O_WRONLY | LFS_O_CREAT | LFS_O_APPEND);

  if (ret < 0) {
    return DATA_LOG_ERROR;
  }

  /* Write data at the end of the file */
  ret = lfs_file_write(lfs, &file, data, size);
  if (ret < 0) {
    lfs_file_close(lfs, &file);
    return DATA_LOG_ERROR;
  }

  /* Force filesystem synchronization */
  ret = lfs_file_sync(lfs, &file);
  if (ret < 0) {
    lfs_file_close(lfs, &file);
    return DATA_LOG_ERROR;
  }

  /* Close file */
  ret = lfs_file_close(lfs, &file);
  if (ret < 0) {
    return DATA_LOG_ERROR_FILE_SYSTEM;
  }

  return DATA_LOG_OK;
}
