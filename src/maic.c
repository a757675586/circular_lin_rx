/**
 * @file main.c
 * @brief LIN协议主程序 / LIN protocol main program.
 * @author [Your Name] / [您的姓名]
 * @date 2025-10-28
 * @version 1.0
 * @details 初始化LIN驱动，处理接收和Break事件 / Initializes LIN driver, handles RX and break events.
 * @note 使用lin_port.h抽象硬件 / Uses lin_port.h for hardware abstraction.
 */

#include "lin_port.h"
#include "lin_protocol.h"
#include <stdio.h>

// Global variables
// 全局变量
extern RxDriver g_lin_driver;
extern LinContext g_lin_ctx;
extern uint8_t Rx_Break_Flag;
// Protocol callbacks for RX driver
// 接收驱动的协议回调
static ProtocolCallbacks lin_cb = {
    .init = lin_init,
    .receive_byte = lin_receive_byte,
    .process_data = lin_process_data,
    .deinit = lin_deinit};

/** @brief Main function.
 *  主函数。
 *  @return int Exit code (0 for success). 退出码（0表示成功）。
 */
int main(void)
{
    // Get UART operations interface
    // 获取UART操作接口
    const UartOps *uart_ops = lin_port_get_uart_ops();
    if (uart_ops == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[MAIN] Null UART ops\n");
        while (1)
            ;
    }
    uart_ops->init(19200);
    // Initialize LIN context
    // 初始化LIN上下文
    g_lin_ctx.uart_ops = uart_ops;
    g_lin_ctx.break_flag = &Rx_Break_Flag;

    // Set time base callback
    // 设置时间基准回调
    set_time_base(&g_lin_ctx, get_time_ms);

    // Initialize RX driver with LIN protocol
    // 使用LIN协议初始化接收驱动
    rx_error_t err = rx_driver_init(&g_lin_driver, DEFAULT_BUFFER_SIZE,
                                    &lin_cb, &g_lin_ctx);
    if (err != RX_SUCCESS)
    {
        LIN_LOG(LIN_LOG_ERROR, "[MAIN] Driver init failed: %d\n", err);
        while (1)
            ;
    }

    // Register UART callbacks
    // 注册UART回调
    err = uart_ops->register_rx_cb(rx_byte_callback);
    if (err != RX_SUCCESS)
    {
        LIN_LOG(LIN_LOG_ERROR, "[MAIN] RX callback register failed: %d\n", err);
        while (1)
            ;
    }
    err = uart_ops->register_break_cb(por_break_callback);
    if (err != RX_SUCCESS)
    {
        LIN_LOG(LIN_LOG_ERROR, "[MAIN] Break callback register failed: %d\n", err);
        while (1)
            ;
    }

    LIN_LOG(LIN_LOG_INFO, "[MAIN] System initialized\n");

    // Main loop
    // 主循环
    while (1)
    {
        size_t avail = rx_driver_available(&g_lin_driver);
        if (avail > 0)
        { // LIN最小帧：Synch+PID+Checksum
            LIN_LOG(LIN_LOG_DEBUG, "[LIN] cirular rx buffer byte:%d\n", avail);
            rx_driver_process(&g_lin_driver);
        }

        // 防止缓冲区溢出
        if (avail > MAX_BUF_SIZE - 8)
        {
            rx_driver_clear_buffer(&g_lin_driver);
            LIN_LOG(LIN_LOG_DEBUG, "[MAIN] Buffer near full, cleared\n");
        }
    }

    // Cleanup (unreachable in embedded context)
    // 清理（嵌入式上下文中不可达）
    rx_driver_deinit(&g_lin_driver);
    return 0;
}
