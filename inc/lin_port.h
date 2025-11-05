/**
 * @file lin_port.h
 * @brief LIN硬件抽象接口定义 / LIN hardware abstraction interface definitions.
 * @author [Your Name] / [您的姓名]
 * @date 2025-10-28
 * @version 1.0
 * @details 定义UART操作接口以提高可移植性 / Defines UART ops for portability.
 * @note 用户需定义一个MCU宏（如LIN_PORT_MCU_STM32） / User must define one MCU macro.
 */

#ifndef LIN_PORT_H
#define LIN_PORT_H

#include <stdint.h>
#include <stddef.h>
#include "circular_rx_driver.h" // For rx_error_t

/** @brief Define target MCU (user must set exactly one to 1).
 *  定义目标MCU（用户必须设置一个为1）。 */
#ifndef LIN_PORT_MCU_STM32
#define LIN_PORT_MCU_STM32 0 /*!< STM32 support. STM32支持。 */
#endif
#ifndef LIN_PORT_MCU_CH32V
#define LIN_PORT_MCU_CH32V 1 /*!< CH32V support. CH32V支持。 */
#endif

/* ---------- 对外提供的回调类型 ---------- */
typedef void (*rx_byte_cb_t)(uint8_t byte);
typedef void (*break_cb_t)(void);

/* ---------- 全局回调指针（供中断使用） ---------- */
extern rx_byte_cb_t g_rx_byte_cb;
extern break_cb_t g_break_cb;

#if LIN_PORT_MCU_CH32V

void rx_byte_callback(uint8_t byte);
void por_break_callback(void);
uint32_t get_time_ms(void);

#endif
// Static assert to ensure exactly one MCU is defined
// 静态断言确保定义了一个MCU
// #define _STATIC_ASSERT(COND, MSG) typedef char static_assertion_##MSG[(COND) ? 1 : -1]
// STATIC_ASSERT(LIN_PORT_MCU_STM32 + LIN_PORT_MCU_CH32V == 1,
//              exactly_one_mcu_must_be_defined);

/** @brief UART operations interface for LIN portability.
 *  LIN UART操作接口，用于可移植性。 */
typedef struct
{
    /** @brief Initialize UART hardware.
     *  初始化UART硬件。
     *  @param baud_rate Baud rate (e.g., 9600). 波特率（如9600）。
     *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
    rx_error_t (*init)(uint32_t baud_rate);

    /** @brief Send data over UART.
     *  通过UART发送数据。
     *  @param data Data buffer. 数据缓冲区。
     *  @param len Length to send. 发送长度。
     *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
    rx_error_t (*send_data)(const uint8_t *data, size_t len);

    /** @brief Register receive callback.
     *  注册接收回调。
     *  @param cb Callback for received byte. 接收字节回调。
     *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
    rx_error_t (*register_rx_cb)(void (*cb)(uint8_t byte));

    /** @brief Register break detection callback.
     *  注册Break检测回调。
     *  @param cb Callback for break event. Break事件回调。
     *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
    rx_error_t (*register_break_cb)(void (*cb)(void));

    /** @brief Deinitialize UART.
     *  销毁UART。
     *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
    rx_error_t (*deinit)(void);
} UartOps;

/** @brief Get UART operations interface.
 *  获取UART操作接口。
 *  @return const UartOps* Pointer to operations based on MCU. 根据MCU的操作指针。
 *  @note Triggers compilation error if no MCU defined. 如果未定义MCU，触发编译错误。
 */
const UartOps *lin_port_get_uart_ops(void);

#endif // LIN_PORT_H
