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
data_log_err_t fs_get_log_entry_count(lfs_t *lfs, const char *filename, size_t entry_size, uint32_t *entry_count) {
  int ret;
  lfs_file_t file;
  lfs_soff_t file_size;

  /* Basic parameter validation */
  if ((lfs == NULL) ||
      (filename == NULL) ||
      (entry_size == 0U) ||
      (entry_count == NULL)) {
    return DATA_LOG_ERROR_NULL_POINTER;
  }

  *entry_count = 0U;

  /* Open file in read-only mode */
  ret = lfs_file_open(lfs, &file, filename, LFS_O_RDONLY);
  if (ret < 0) {
    return DATA_LOG_ERROR;  // File open failed
  }

  /* Get file size */
  file_size = lfs_file_size(lfs, &file);
  if (file_size < 0) {
    lfs_file_close(lfs, &file);
    return DATA_LOG_ERROR;  // File open failed
  }

  /* Close file */
  ret = lfs_file_close(lfs, &file);
  if (ret < 0) {
    return DATA_LOG_ERROR;  // File open close
  }

  /* Calculate number of entries */
  *entry_count = (uint32_t)(file_size / (lfs_soff_t)entry_size);

  return DATA_LOG_OK;
}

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
data_log_err_t fs_clear_file(lfs_t *lfs, const char *filename) {
  int ret;
  lfs_file_t file;

  /* Basic parameter validation */
  if ((lfs == NULL) || (filename == NULL)) {
    return DATA_LOG_ERROR_NULL_POINTER;
  }

  /*
   * Open file with:
   * - Read/Write access
   * - Create if it does not exist
   * - Truncate to zero length
   */
  ret = lfs_file_open(lfs,
                      &file,
                      filename,
                      LFS_O_RDWR | LFS_O_CREAT | LFS_O_TRUNC);

  if (ret < 0) {
    return DATA_LOG_ERROR;
  }

  /* Close file */
  ret = lfs_file_close(lfs, &file);
  if (ret < 0) {
    return DATA_LOG_ERROR;  //
  }

  return DATA_LOG_OK;
}
