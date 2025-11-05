/**
 * @file circular_rx_driver.c
 * @brief 环形缓冲区接收驱动实现 / Circular buffer RX driver implementation.
 * @author [Your Name] / [您的姓名]
 * @date 2025-10-28
 * @version 1.0
 * @details 实现环形缓冲区和驱动功能 / Implements circular buffer and driver functions.
 * @note 使用静态池分配缓冲区 / Uses static pool for buffer allocation.
 */

#include "circular_rx_driver.h"
#include "lin_protocol.h"
#include <string.h>
#include <stdio.h>

/** @brief Global log level for RX module.
 *  RX模块全局日志级别。 */
#define RX_LOG_LEVEL LIN_LOG_LEVEL

/** @brief RX logging macro.
 *  RX日志宏。
 *  @param level Log level (LIN_LOG_OFF, LIN_LOG_ERROR, etc.). 日志级别。
 *  @param ... Format string and arguments. 格式化字符串和参数。 */
#define RX_LOG(level, ...) LIN_LOG(level, __VA_ARGS__)

// Global static pool
// 全局静态池
StaticMemoryPool g_static_pool = {0};

/** @brief Write to circular buffer.
 *  写入环形缓冲区。
 *  @param impl Buffer implementation. 缓冲区实现。
 *  @param data Data to write. 要写入的数据。
 *  @param len Length to write. 写入长度。
 *  @return size_t Bytes written. 写入的字节数。 */
static size_t circular_write(void *impl, const uint8_t *data, size_t len)
{
    if (impl == NULL || data == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Null pointer in write\n");
        return 0;
    }
    CircularBufferImpl *cb = (CircularBufferImpl *)impl;
    size_t space = cb->capacity - cb->count;
    if (len > space)
    {
        RX_LOG(LIN_LOG_WARNING, "[RX] Write truncated: %d > %d\n", len, space);
        len = space;
    }
    if (len == 0)
        return 0;

    size_t written = 0;
    while (written < len)
    {
        cb->buffer[cb->head] = data[written];
        cb->head = (cb->head + 1) % cb->capacity;
        ++written;
        ++cb->count;
    }
    RX_LOG(LIN_LOG_DEBUG, "[RX] Wrote %d bytes\n", written);
    return written;
}

/** @brief Read from circular buffer.
 *  从环形缓冲区读取。
 *  @param impl Buffer implementation. 缓冲区实现。
 *  @param buf Output buffer. 输出缓冲区。
 *  @param len Length to read. 读取长度。
 *  @return size_t Bytes read. 读取的字节数。 */
static size_t circular_read(void *impl, uint8_t *buf, size_t len)
{
    if (impl == NULL || buf == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Null pointer in read\n");
        return 0;
    }
    CircularBufferImpl *cb = (CircularBufferImpl *)impl;
    if (len > cb->count)
    {
        RX_LOG(LIN_LOG_WARNING, "[RX] Read truncated: %d > %d\n", len, cb->count);
        len = cb->count;
    }
    if (len == 0)
        return 0;

    size_t read_bytes = 0;
    while (read_bytes < len)
    {
        buf[read_bytes] = cb->buffer[cb->tail];
        cb->tail = (cb->tail + 1) % cb->capacity;
        ++read_bytes;
        --cb->count;
    }
    RX_LOG(LIN_LOG_DEBUG, "[RX] Read %d bytes\n", read_bytes);
    return read_bytes;
}

/** @brief Get available space in buffer.
 *  获取缓冲区可用空间。
 *  @param impl Buffer implementation. 缓冲区实现。
 *  @return size_t Available bytes. 可用字节数。 */
static size_t circular_available_space(void *impl)
{
    if (impl == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Null pointer in available_space\n");
        return 0;
    }
    CircularBufferImpl *cb = (CircularBufferImpl *)impl;
    return cb->capacity - cb->count;
}

/** @brief Get used bytes in buffer.
 *  获取缓冲区已用字节数。
 *  @param impl Buffer implementation. 缓冲区实现。
 *  @return size_t Used bytes. 已用字节数。 */
static size_t circular_used_bytes(void *impl)
{
    if (impl == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Null pointer in used_bytes\n");
        return 0;
    }
    CircularBufferImpl *cb = (CircularBufferImpl *)impl;
    return cb->count;
}

/** @brief Clear circular buffer.
 *  清空环形缓冲区。
 *  @param impl Buffer implementation. 缓冲区实现。 */
static void circular_clear(void *impl)
{
    if (impl == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Null pointer in clear\n");
        return;
    }
    CircularBufferImpl *cb = (CircularBufferImpl *)impl;
    cb->head = 0;
    cb->tail = 0;
    cb->count = 0;
    memset(cb->buffer, 0, cb->capacity);
    RX_LOG(LIN_LOG_DEBUG, "[RX] Buffer cleared\n");
}

/** @brief Initialize static pool.
 *  初始化静态池。
 *  @note Called once during driver init. 在驱动初始化时调用一次。 */
static void init_static_pool(void)
{
    if (g_static_pool.next_free != 0)
        return;
    for (size_t i = 0; i < STATIC_POOL_SIZE; ++i)
    {
        g_static_pool.used[i] = false;
        g_static_pool.iface[i].write = circular_write;
        g_static_pool.iface[i].read = circular_read;
        g_static_pool.iface[i].available_space = circular_available_space;
        g_static_pool.iface[i].used_bytes = circular_used_bytes;
        g_static_pool.iface[i].clear = circular_clear;
    }
    g_static_pool.next_free = 0;
    RX_LOG(LIN_LOG_DEBUG, "[RX] Static pool initialized\n");
}

/** @brief Create a circular buffer.
 *  创建环形缓冲区。
 *  @param impl_out Output buffer implementation. 输出缓冲区实现。
 *  @param capacity Buffer capacity. 缓冲区容量。
 *  @param pool Static memory pool. 静态内存池。
 *  @param pool_idx Output pool index. 输出池索引。
 *  @return BufferInterface* Interface or NULL on failure. 接口或NULL。 */
static BufferInterface *static_circular_buffer_create(
    CircularBufferImpl **impl_out, size_t capacity, StaticMemoryPool *pool,
    size_t *pool_idx)
{
    if (capacity == 0 || capacity > MAX_BUF_SIZE || pool == NULL ||
        impl_out == NULL || pool_idx == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Invalid param in create\n");
        return NULL;
    }
    if (pool->next_free >= STATIC_POOL_SIZE)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Pool exhausted\n");
        return NULL;
    }

    size_t idx = pool->next_free++;
    if (pool->used[idx])
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Pool index %d already used\n", idx);
        return NULL;
    }

    CircularBufferImpl *impl = &pool->impl[idx];
    impl->head = 0;
    impl->tail = 0;
    impl->capacity = capacity;
    impl->count = 0;
    memset(impl->buffer, 0, capacity);

    pool->used[idx] = true;
    *pool_idx = idx;
    *impl_out = impl;
    RX_LOG(LIN_LOG_DEBUG, "[RX] Buffer created at index %d\n", idx);
    return &pool->iface[idx];
}

/** @brief Destroy a circular buffer.
 *  销毁环形缓冲区。
 *  @param pool Static memory pool. 静态内存池。
 *  @param pool_idx Pool index to free. 要释放的池索引。 */
static void static_circular_buffer_destroy(StaticMemoryPool *pool,
                                           size_t pool_idx)
{
    if (pool == NULL || pool_idx >= STATIC_POOL_SIZE)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Invalid param in destroy\n");
        return;
    }
    pool->used[pool_idx] = false;
    RX_LOG(LIN_LOG_DEBUG, "[RX] Buffer destroyed at index %d\n", pool_idx);
}

/** @brief Initialize RX driver.
 *  初始化RX驱动。
 *  @param driver Driver instance. 驱动实例。
 *  @param buffer_size Buffer size (0 for default). 缓冲区大小（0为默认）。
 *  @param proto_cb Protocol callbacks. 协议回调。
 *  @param proto_ctx Protocol context. 协议上下文。
 *  @return rx_error_t Success or error code. 成功或错误码。 */
rx_error_t rx_driver_init(RxDriver *driver, size_t buffer_size,
                          ProtocolCallbacks *proto_cb, void *proto_ctx)
{
    if (driver == NULL || proto_cb == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Null pointer in init\n");
        return RX_INVALID_PARAM;
    }

    init_static_pool();

    CircularBufferImpl *cb_impl = NULL;
    size_t pool_idx = 0;
    BufferInterface *iface = static_circular_buffer_create(
        &cb_impl, buffer_size ? buffer_size : DEFAULT_BUFFER_SIZE,
        &g_static_pool, &pool_idx);
    if (iface == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Buffer create failed\n");
        return RX_POOL_EXHAUSTED;
    }

    driver->iface = iface;
    driver->buffer_impl = cb_impl;
    driver->proto_cb = proto_cb;
    driver->proto_ctx = proto_ctx;
    driver->pool_index = pool_idx;

    if (proto_cb->init != NULL)
    {
        rx_error_t err = proto_cb->init(proto_ctx);
        if (err != RX_SUCCESS)
        {
            RX_LOG(LIN_LOG_ERROR, "[RX] Proto init failed: %d\n", err);
            return err;
        }
    }
    RX_LOG(LIN_LOG_INFO, "[RX] Driver initialized\n");
    return RX_SUCCESS;
}

/** @brief Deinitialize RX driver.
 *  销毁RX驱动。
 *  @param driver Driver instance. 驱动实例。 */
void rx_driver_deinit(RxDriver *driver)
{
    if (driver == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Null pointer in deinit\n");
        return;
    }

    if (driver->proto_cb != NULL && driver->proto_cb->deinit != NULL)
    {
        driver->proto_cb->deinit(driver->proto_ctx);
    }

    if (driver->pool_index < STATIC_POOL_SIZE)
    {
        static_circular_buffer_destroy(&g_static_pool, driver->pool_index);
    }

    memset(driver, 0, sizeof(RxDriver));
    RX_LOG(LIN_LOG_INFO, "[RX] Driver deinitialized\n");
}

/** @brief Receive a byte.
 *  接收字节。
 *  @param driver Driver instance. 驱动实例。
 *  @param byte Byte to receive. 要接收的字节。
 *  @return rx_error_t Success or error code. 成功或错误码。 */
rx_error_t rx_driver_receive(RxDriver *driver, uint8_t byte)
{
    if (driver == NULL || driver->proto_cb == NULL ||
        driver->proto_cb->receive_byte == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Invalid param in receive\n");
        return RX_INVALID_PARAM;
    }

    rx_error_t err = driver->proto_cb->receive_byte(driver->proto_ctx, byte);
    if (err != RX_SUCCESS)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Proto receive failed: %d\n", err);
        return err;
    }

    size_t space = driver->iface->available_space(driver->buffer_impl);
    if (space > 0)
    {
        size_t written = driver->iface->write(driver->buffer_impl, &byte, 1);
        if (written == 0)
        {
            RX_LOG(LIN_LOG_ERROR, "[RX] Write failed in receive\n");
            return RX_BUFFER_FULL;
        }
    }
    else
    {
        //        RX_LOG(LIN_LOG_WARNING, "[RX] Buffer full in receive\n");
        return RX_BUFFER_FULL;
    }
    //    RX_LOG(LIN_LOG_DEBUG, "[RX] Byte received: 0x%02X\n", byte);
    return RX_SUCCESS;
}

/** @brief Process buffered data.
 *  处理缓冲数据。
 *  @param driver Driver instance. 驱动实例。
 *  @return rx_error_t Success or error code. 成功或错误码。 */
rx_error_t rx_driver_process(RxDriver *driver)
{
    if (driver == NULL || driver->proto_cb == NULL ||
        driver->proto_cb->process_data == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Invalid param in process\n");
        return RX_INVALID_PARAM;
    }

    size_t used = driver->iface->used_bytes(driver->buffer_impl);
    if (used == 0)
    {
        RX_LOG(LIN_LOG_DEBUG, "[RX] No data to process\n");
        return RX_BUFFER_EMPTY;
    }

#define TEMP_BUF_SIZE 128
    uint8_t temp_buf[TEMP_BUF_SIZE] = {0};
    size_t to_read = (used > TEMP_BUF_SIZE) ? TEMP_BUF_SIZE : used;
    size_t processed = 0;

    size_t read = driver->iface->read(driver->buffer_impl, temp_buf, to_read);
    rx_error_t err = driver->proto_cb->process_data(driver->proto_ctx, temp_buf,
                                                    read, &processed);

    if (processed < read)
    {
        size_t remaining = read - processed;
        size_t written = driver->iface->write(driver->buffer_impl,
                                              temp_buf + processed, remaining);
        if (written != remaining)
        {
            RX_LOG(LIN_LOG_ERROR, "[RX] Failed to write back %d bytes\n", remaining);
            return RX_BUFFER_FULL;
        }
        RX_LOG(LIN_LOG_DEBUG, "[RX] Wrote back %d remaining bytes\n", written);
    }

    if (err != RX_SUCCESS)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Process failed: %d\n", err);
    }
    else
    {
        RX_LOG(LIN_LOG_INFO, "[RX] Processed %d bytes\n", processed);
    }
    return err;
}

/** @brief Get available bytes in buffer.
 *  获取缓冲区可用字节数。
 *  @param driver Driver instance. 驱动实例。
 *  @return size_t Number of bytes in buffer. 缓冲区字节数。 */
size_t rx_driver_available(RxDriver *driver)
{
    if (driver == NULL || driver->iface == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Null pointer in available\n");
        return 0;
    }
    return driver->iface->used_bytes(driver->buffer_impl);
}

/** @brief Clear buffer.
 *  清空缓冲区。
 *  @param driver Driver instance. 驱动实例。 */
void rx_driver_clear_buffer(RxDriver *driver)
{
    if (driver == NULL || driver->iface == NULL)
    {
        RX_LOG(LIN_LOG_ERROR, "[RX] Null pointer in clear_buffer\n");
        return;
    }
    driver->iface->clear(driver->buffer_impl);
    RX_LOG(LIN_LOG_INFO, "[RX] Driver buffer cleared\n");
}
