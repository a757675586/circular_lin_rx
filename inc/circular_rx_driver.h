/**
 * @file circular_rx_driver.h
 * @brief 环形缓冲区接收驱动定义 / Circular buffer RX driver definitions.
 * @author [Your Name] / [您的姓名]
 * @date 2025-10-28
 * @version 1.0
 * @details 定义环形缓冲区和驱动接口 / Defines circular buffer and driver interfaces.
 * @note 使用桥接模式解耦实现 / Uses bridge pattern for decoupling.
 */

#ifndef CIRCULAR_RX_DRIVER_H
#define CIRCULAR_RX_DRIVER_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/** @brief Default buffer size.
 *  默认缓冲区大小。 */
#define DEFAULT_BUFFER_SIZE 128

/** @brief Maximum buffer size.
 *  最大缓冲区大小。 */
#define MAX_BUF_SIZE 256

/** @brief Static pool size.
 *  静态池大小。 */
#define STATIC_POOL_SIZE 2

/** @brief Error codes for RX operations.
 *  RX操作的错误码。 */
typedef enum
{
    RX_SUCCESS = 0,   /*!< Operation successful. 操作成功。 */
    RX_BUFFER_FULL,   /*!< Buffer is full. 缓冲区已满。 */
    RX_BUFFER_EMPTY,  /*!< Buffer is empty. 缓冲区为空。 */
    RX_INVALID_PARAM, /*!< Invalid parameter. 无效参数。 */
    RX_POOL_EXHAUSTED /*!< Static pool exhausted. 静态池耗尽。 */
} rx_error_t;

/** @brief Buffer operation interface (bridge pattern).
 *  缓冲操作接口（桥接模式）。 */
typedef struct
{
    /** @brief Write to buffer.
     *  写入缓冲区。
     *  @param impl Buffer implementation. 缓冲区实现。
     *  @param data Data to write. 要写入的数据。
     *  @param len Length to write. 写入长度。
     *  @return size_t Bytes written. 写入的字节数。 */
    size_t (*write)(void *impl, const uint8_t *data, size_t len);

    /** @brief Read from buffer.
     *  从缓冲区读取。
     *  @param impl Buffer implementation. 缓冲区实现。
     *  @param buf Output buffer. 输出缓冲区。
     *  @param len Length to read. 读取长度。
     *  @return size_t Bytes read. 读取的字节数。 */
    size_t (*read)(void *impl, uint8_t *buf, size_t len);

    /** @brief Get available space.
     *  获取可用空间。
     *  @param impl Buffer implementation. 缓冲区实现。
     *  @return size_t Available bytes. 可用字节数。 */
    size_t (*available_space)(void *impl);

    /** @brief Get used bytes.
     *  获取已用字节数。
     *  @param impl Buffer implementation. 缓冲区实现。
     *  @return size_t Used bytes. 已用字节数。 */
    size_t (*used_bytes)(void *impl);

    /** @brief Clear buffer.
     *  清空缓冲区。
     *  @param impl Buffer implementation. 缓冲区实现。 */
    void (*clear)(void *impl);
} BufferInterface;

/** @brief Protocol callbacks interface (bridge pattern).
 *  协议回调接口（桥接模式）。 */
typedef struct
{
    /** @brief Initialize protocol.
     *  初始化协议。
     *  @param proto_ctx Protocol context. 协议上下文。
     *  @return rx_error_t Success or error code. 成功或错误码。 */
    rx_error_t (*init)(void *proto_ctx);

    /** @brief Receive a byte.
     *  接收字节。
     *  @param proto_ctx Protocol context. 协议上下文。
     *  @param byte Received byte. 接收的字节。
     *  @return rx_error_t Success or error code. 成功或错误码。 */
    rx_error_t (*receive_byte)(void *proto_ctx, uint8_t byte);

    /** @brief Process buffered data.
     *  处理缓冲数据。
     *  @param proto_ctx Protocol context. 协议上下文。
     *  @param data Input data. 输入数据。
     *  @param len Data length. 数据长度。
     *  @param processed Bytes processed. 已处理字节数。
     *  @return rx_error_t Success or error code. 成功或错误码。 */
    rx_error_t (*process_data)(void *proto_ctx, uint8_t *data, size_t len,
                               size_t *processed);

    /** @brief Deinitialize protocol.
     *  销毁协议。
     *  @param proto_ctx Protocol context. 协议上下文。 */
    void (*deinit)(void *proto_ctx);
} ProtocolCallbacks;

/** @brief Circular buffer implementation.
 *  环形缓冲实现。 */
typedef struct
{
    uint8_t buffer[MAX_BUF_SIZE]; /*!< Buffer storage. 缓冲区存储。 */
    size_t head;                  /*!< Head index. 头索引。 */
    size_t tail;                  /*!< Tail index. 尾索引。 */
    size_t capacity;              /*!< Buffer capacity. 缓冲区容量。 */
    size_t count;                 /*!< Current byte count. 当前字节数。 */
} CircularBufferImpl;

/** @brief Static memory pool for buffers.
 *  静态内存池用于缓冲区。 */
typedef struct
{
    CircularBufferImpl impl[STATIC_POOL_SIZE]; /*!< Buffer instances. 缓冲区实例。 */
    BufferInterface iface[STATIC_POOL_SIZE];   /*!< Interfaces. 接口。 */
    bool used[STATIC_POOL_SIZE];               /*!< Usage flags. 使用标志。 */
    size_t next_free;                          /*!< Next free index. 下一个可用索引。 */
} StaticMemoryPool;

/** @brief RX driver main structure.
 *  接收驱动主结构体。 */
typedef struct
{
    BufferInterface *iface;      /*!< Buffer interface. 缓冲区接口。 */
    void *buffer_impl;           /*!< Buffer implementation. 缓冲区实现。 */
    ProtocolCallbacks *proto_cb; /*!< Protocol callbacks. 协议回调。 */
    void *proto_ctx;             /*!< Protocol context. 协议上下文。 */
    size_t pool_index;           /*!< Pool index. 池索引。 */
} RxDriver;

// Function declarations
// 函数声明
/** @brief Initialize RX driver.
 *  初始化RX驱动。
 *  @param driver Driver instance. 驱动实例。
 *  @param buffer_size Buffer size (0 for default). 缓冲区大小（0为默认）。
 *  @param proto_cb Protocol callbacks. 协议回调。
 *  @param proto_ctx Protocol context. 协议上下文。
 *  @return rx_error_t Success or error code. 成功或错误码。 */
rx_error_t rx_driver_init(RxDriver *driver, size_t buffer_size,
                          ProtocolCallbacks *proto_cb, void *proto_ctx);

/** @brief Deinitialize RX driver.
 *  销毁RX驱动。
 *  @param driver Driver instance. 驱动实例。 */
void rx_driver_deinit(RxDriver *driver);

/** @brief Receive a byte.
 *  接收字节。
 *  @param driver Driver instance. 驱动实例。
 *  @param byte Byte to receive. 要接收的字节。
 *  @return rx_error_t Success or error code. 成功或错误码。 */
rx_error_t rx_driver_receive(RxDriver *driver, uint8_t byte);

/** @brief Process buffered data.
 *  处理缓冲数据。
 *  @param driver Driver instance. 驱动实例。
 *  @return rx_error_t Success or error code. 成功或错误码。 */
rx_error_t rx_driver_process(RxDriver *driver);

/** @brief Get available bytes.
 *  获取可用字节数。
 *  @param driver Driver instance. 驱动实例。
 *  @return size_t Number of bytes in buffer. 缓冲区字节数。 */
size_t rx_driver_available(RxDriver *driver);

/** @brief Clear buffer.
 *  清空缓冲区。
 *  @param driver Driver instance. 驱动实例。 */
void rx_driver_clear_buffer(RxDriver *driver);

extern StaticMemoryPool g_static_pool;

#endif // STATIC_CIRCULAR_BUFFER_RX_DRIVER_H
