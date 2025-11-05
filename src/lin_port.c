/**
 * @file lin_port.c
 * @brief LIN硬件抽象实现，支持STM32和CH32V / LIN hardware abstraction for STM32 and CH32V.
 * @author [Your Name] / [您的姓名]
 * @date 2025-10-28
 * @version 1.0
 * @details 实现UART操作接口，基于MCU宏选择 / Implements UART ops based on MCU macro.
 * @note STM32实现完整，CH32V为占位 / STM32 fully implemented, CH32V placeholder.
 */

#include "lin_port.h"
#include <string.h>
#include "lin_protocol.h"
#include "circular_rx_driver.h"

/* ---------- 全局回调指针定义（文件作用域） ---------- */
rx_byte_cb_t g_rx_byte_cb = NULL;
break_cb_t g_break_cb = NULL;

// Static FID table
// 静态FID表
LIN_Device_Frame_t UnconditionalCmdsTable[DEFAULT_LINS_FID_SIZE] = {
    [FID_COLOR_CTRL_INDEX] = {
        .frame_id = FID_COLOR_CTRL,
        .msg_type = LIN_MSG_TYPE_RX,
        .checksum = LIN_CHECKSUM_CLASSIC,
        .length = LIN_BUFF_SIZE,
        .frameIsValid = true,
    },
    [FID_STATUS_FRAME_INDEX] = {
        .frame_id = FID_STATUS_FRAME,
        .msg_type = LIN_MSG_TYPE_TX,
        .checksum = LIN_CHECKSUM_CLASSIC,
        .length = 1,
        .frameIsValid = true,
    },
    [USER_DATA_REPORT_INDEX] = {
        .frame_id = USER_DATA_REPORT,
        .msg_type = LIN_MSG_TYPE_TX,
        .checksum = LIN_CHECKSUM_ENHANCED,
        .length = 5,
        .frameIsValid = true,
        .linkedEventTriggerFidTableIndex = EVENT_TRIGGERED_INDEX,
    },
    [EVENT_TRIGGERED_INDEX] = {
        .frame_id = EVENT_TRIGGER_DATA_REPORT,
        .msg_type = LIN_MSG_TYPE_TX_EVENT,
        .checksum = LIN_CHECKSUM_ENHANCED,
        .length = LIN_BUFF_SIZE,
        .frameIsValid = true,
        .eventTriggered = true,
        .linkedEventTriggerFidTableIndex = USER_DATA_REPORT_INDEX,
    },
    [FID_COMMAND_CTRL_INDEX] = {
        .frame_id = FID_COMMAND_CTRL,
        .msg_type = LIN_MSG_TYPE_RX,
        .checksum = LIN_CHECKSUM_ENHANCED,
        .length = LIN_BUFF_SIZE,
        .frameIsValid = true,
    },
};

/** @brief Handle color-control commands from LIN frame.
 *  根据LIN帧解析并执行颜色控制命令。
 *  @param frame  Constant pointer to the received LIN frame.
 *              接收到的LIN帧常量指针。
 *  @return None.
 *  @note   仅在完整帧接收后调用，用户可在此添加LED/RGB控制逻辑。
 */
void APPL_HandleColorControlCommands(LIN_Device_Frame_t const *frame)
{
    // TODO: 在app层调用该函数
    ColorCtrlFrame_t const *color = (ColorCtrlFrame_t const *)((void const *)frame->data);

    switch (color->command)
    {
    case CMD_COLOR_CTRL_XYY:
        break;
    case CMD_COLOR_CTRL_XYY_EXT:
        break;
    case CMD_COLOR_CTRL_HSL:
        break;
    case CMD_COLOR_CTRL_RGBL:
        break;
    case CMD_COLOR_CTRL_RGB:
        break;
    case CMD_COLOR_CTRL_PWM:
        break;
    case CMD_COLOR_CTRL_LUV:
        break;
    case CMD_COLOR_CTRL_XY_ABS_Y:
        break;
    case CMD_COLOR_CTRL_ABS_L_UV:
        break;
    case CMD_COLOR_CTRL_sRGB_ABS_L:
        break;
    default:
        break;
    }
}

/** @brief Fill data for published commands in ISR.
 *  在中断中填充发布命令的数据。
 *  @param frame Frame to fill with data. 要填充数据的帧。
 *  @note Sets frame data to 0xFF for specific FIDs. 为特定FID设置数据为0xFF。 */
void UnconditionalPublishedCmdsISR(LIN_Device_Frame_t *const frame)
{
    if (frame == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null frame in published ISR\n");
        return;
    }
    frame->frame_id &= 0x3F;
    if (frame->frame_id == UnconditionalCmdsTable[FID_STATUS_FRAME_INDEX].frame_id)
    {
        for (uint8_t i = 0; i < frame->length; ++i)
        {
            frame->data[i] = 0xFF;
        }
        LIN_LOG(LIN_LOG_DEBUG, "[LIN] Filled status frame\n");
    }
    else if (frame->frame_id == UnconditionalCmdsTable[USER_DATA_REPORT_INDEX].frame_id)
    {
        for (uint8_t i = 0; i < frame->length; ++i)
        {
            frame->data[i] = 0xFF;
        }
        LIN_LOG(LIN_LOG_DEBUG, "[LIN] Filled user data report\n");
    }
    else if (frame->frame_id == UnconditionalCmdsTable[EVENT_TRIGGERED_INDEX].frame_id)
    {
        if (frame->eventTriggered)
        {
            for (uint8_t i = 0; i < frame->length; ++i)
            {
                frame->data[i] = 0xFF;
            }
            LIN_LOG(LIN_LOG_DEBUG, "[LIN] Filled event trigger data\n");
        }
        else
        {
            LIN_LOG(LIN_LOG_WARNING, "[LIN] Event not triggered\n");
        }
    }
    else
    {
        LIN_LOG(LIN_LOG_WARNING, "[LIN] Unknown FID 0x%02X\n", frame->frame_id);
    }
}

/** @brief Handle subscribed LIN commands.
 *  处理订阅的LIN命令。
 *  @param frame Frame to process. 要处理的帧。
 *  @note Processes color control, command control, and triggers TX_EVENT.
 *        处理颜色控制、命令控制，并触发TX_EVENT。 */
void UnconditionalSubscribedCmdsHandle(LIN_Device_Frame_t const *frame)
{
    if (frame == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null frame in subscribed handle\n");
        return;
    }
    LIN_LOG(LIN_LOG_INFO, "[LIN] Handle frame ID=0x%02X, len=%u, valid=%u\n",
            frame->frame_id, frame->length, frame->frameIsValid);

    if (frame->frame_id == UnconditionalCmdsTable[FID_COLOR_CTRL_INDEX].frame_id)
    {
        LIN_LOG(LIN_LOG_INFO, "[LIN] Color ctrl: data[0]=0x%02X\n", frame->data[0]);
        // TODO: APPL_HandleColorControlCommands(frame);
        APPL_HandleColorControlCommands(frame);
    }
    if (frame->frame_id == UnconditionalCmdsTable[FID_COMMAND_CTRL_INDEX].frame_id)
    {
        LIN_LOG(LIN_LOG_INFO, "[LIN] Cmd ctrl: data[0]=0x%02X\n", frame->data[0]);
        if (frame->data[0] == 0xC2)
        {
            LIN_LOG(LIN_LOG_INFO, "[LIN] FLASH unprotect\n");
            // TODO: f_FLASH_CodeProtection(E_FLASH_CODE_UNPROTECT);
        }
        else if (frame->data[0] == 0xC1)
        {
            LIN_LOG(LIN_LOG_INFO, "[LIN] FLASH protect\n");
            // TODO: f_FLASH_CodeProtection(E_FLASH_CODE_PROTECT);
        }
        else if (frame->data[0] == 0xC0)
        {
            LIN_LOG(LIN_LOG_INFO, "[LIN] RGB test\n");
            // TODO: RGB_TEST(frame);
        }
    }
    if (frame->msg_type == LIN_MSG_TYPE_TX_EVENT &&
        frame->linkedEventTriggerFidTableIndex < DEFAULT_LINS_FID_SIZE)
    {
        UnconditionalCmdsTable[frame->linkedEventTriggerFidTableIndex].eventTriggered = true;
        LIN_LOG(LIN_LOG_INFO, "[LIN] TX_EVENT triggered for index %u\n",
                frame->linkedEventTriggerFidTableIndex);
    }
    LIN_LOG(LIN_LOG_INFO, "[LIN] Handle complete\n");
}

// STM32-specific implementation
// STM32特定实现
#if LIN_PORT_MCU_STM32

/** @brief STM32 UART initialization.
 *  STM32 UART初始化。
 *  @param baud_rate Baud rate (e.g., 9600). 波特率（如9600）。
 *  @return rx_error_t RX_SUCCESS or RX_INVALID_PARAM. 成功或无效参数。 */
static rx_error_t stm32_uart_init(uint32_t baud_rate)
{
    if (baud_rate == 0)
    {
        return RX_INVALID_PARAM;
    }

    return RX_SUCCESS;
}

/** @brief STM32 UART send data.
 *  STM32 UART发送数据。
 *  @param data Data buffer. 数据缓冲区。
 *  @param len Length to send. 发送长度。
 *  @return rx_error_t RX_SUCCESS or RX_INVALID_PARAM. 成功或无效参数。 */
static rx_error_t stm32_send_data(const uint8_t *data, size_t len)
{
    if (data == NULL || len == 0)
    {
        return RX_INVALID_PARAM;
    }
    return RX_SUCCESS;
}

/** @brief STM32 register RX callback.
 *  STM32注册接收回调。
 *  @param cb Callback for received byte. 接收字节回调。
 *  @return rx_error_t RX_SUCCESS. 成功。 */
static rx_error_t stm32_register_rx_cb(void (*cb)(uint8_t byte))
{
    g_rx_byte_cb = cb;
    return RX_SUCCESS;
}

/** @brief STM32 register break callback.
 *  STM32注册Break回调。
 *  @param cb Callback for break event. Break事件回调。
 *  @return rx_error_t RX_SUCCESS. 成功。 */
static rx_error_t stm32_register_break_cb(void (*cb)(void))
{
    g_break_cb = cb;
    return RX_SUCCESS;
}

/** @brief STM32 UART deinitialization.
 *  STM32 UART销毁。
 *  @return rx_error_t RX_SUCCESS. 成功。 */
static rx_error_t stm32_uart_deinit(void)
{
    USART_Cmd(USART3, DISABLE);
    g_rx_byte_cb = NULL;
    g_break_cb = NULL;
    return RX_SUCCESS;
}

/** @brief STM32 USART3 IRQ handler.
 *  STM32 USART3中断处理。
 *  @note Calls registered callbacks for RX and break events.
 *        调用注册的RX和Break回调。 */
void USART3_IRQHandler(void)
{
    if (USART_GetITStatus(USART3, USART_IT_LBD) != RESET)
    {
        USART_ClearITPendingBit(USART3, USART_IT_LBD);
        if (g_break_cb != NULL)
        {
            g_break_cb();
        }
    }
    if (USART_GetITStatus(USART3, USART_IT_RXNE) != RESET)
    {
        uint8_t byte = USART_ReceiveData(USART3);
        USART_ClearITPendingBit(USART3, USART_IT_RXNE);
        if (g_rx_byte_cb != NULL)
        {
            g_rx_byte_cb(byte);
        }
    }
}

static const UartOps stm32_uart_ops = {
    .init = stm32_uart_init,
    .send_data = stm32_send_data,
    .register_rx_cb = stm32_register_rx_cb,
    .register_break_cb = stm32_register_break_cb,
    .deinit = stm32_uart_deinit};

#endif // LIN_PORT_MCU_STM32

// CH32V-specific implementation (placeholder)
// CH32V特定实现（占位）
#if LIN_PORT_MCU_CH32V
#include "HW_CH32.h"

/** @brief Count buffer max size.
 *  计数缓冲最大大小。 */
#define CNT_BUFFER_MAX 12
static uint8_t cntBuffer[CNT_BUFFER_MAX] = {0};
static uint8_t cntBufferIndex = 0;
uint8_t Rx_Break_Flag = 0;
// Global variables
// 全局变量
extern RxDriver g_lin_driver;
extern LinContext g_lin_ctx;

/** @brief Time base callback (example implementation).
 *  时间基准回调（示例实现）。
 *  @return Current time in milliseconds. 当前时间（毫秒）。
 *  @note Replace with platform-specific timer. 使用平台特定定时器替换。 */
uint32_t get_time_ms(void)
{
    // TODO: Implement using platform-specific timer (e.g., STM32 SysTick)
    // TODO: 使用平台特定定时器实现（如STM32 SysTick）
    return 0; // Placeholder
}

/** @brief Break detection callback.
 *  Break检测回调。
 *  @note Called from lin_port.c IRQ handler. 从lin_port.c中断处理调用。
 */
void por_break_callback(void)
{
}

/** @brief RX callback for UART.
 *  UART接收回调。
 *  @param byte Received byte. 接收的字节。
 *  @note Called from lin_port.c IRQ handler. 从lin_port.c中断处理调用。
 */
void rx_byte_callback(uint8_t byte)
{
    LinContext *lin = &g_lin_ctx;
    LIN_Device_Frame_t *config = NULL;

    rx_error_t err = rx_driver_receive(&g_lin_driver, byte);
    if (err != RX_SUCCESS)
    {
        // LIN_LOG(LIN_LOG_ERROR, "[IRQ] Receive failed: %d\n", err);
    }
    cntBuffer[cntBufferIndex] = byte;
    cntBufferIndex = (cntBufferIndex + 1) % CNT_BUFFER_MAX;

    // Check for synch and break pattern
    // 检查同步和Break模式
    size_t temp_idx = (cntBufferIndex >= 3) ? (cntBufferIndex - 3) : (CNT_BUFFER_MAX + cntBufferIndex - 3);
    if (cntBuffer[(temp_idx + 1) % CNT_BUFFER_MAX] == 0x55 &&
        cntBuffer[temp_idx % CNT_BUFFER_MAX] == 0x00)
    {
        config = get_frame_config(byte, lin->frame_table, DEFAULT_LINS_FID_SIZE);
        if (config != NULL)
        {
            // When sending a response: Do not receive bytes sent by oneself
            USART_ITConfig(USART3, USART_IT_RXNE, DISABLE);
            if (config->msg_type == LIN_MSG_TYPE_TX ||
                (config->msg_type == LIN_MSG_TYPE_TX_EVENT && config->eventTriggered))
            {
                lin_send_response(lin, config); // Modified: 触发TX
                LIN_LOG(LIN_LOG_DEBUG, "[IRQ] TX response, len=%u\n",
                        config->length);
            }
            USART_ITConfig(USART3, USART_IT_RXNE, ENABLE);
        }
    }
}

/** @brief CH32V UART initialization (placeholder).
 *  CH32V UART初始化（占位）。
 *  @param baud_rate Baud rate. 波特率。
 *  @return rx_error_t RX_SUCCESS or RX_INVALID_PARAM. 成功或无效参数。 */
static rx_error_t ch32v_uart_init(uint32_t baud_rate)
{

    // TODO: Enable LIN transceiver IO port
    // TODO: 使能LIN收发器IO口

    // TODO: Implement CH32V UART initialization
    // TODO: 实现CH32V UART初始化
    if (baud_rate == 0)
        return RX_INVALID_PARAM;

    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);

    /* USART3 TX-->B.10  RX-->B.11 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_11;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* USART波特率 */
    USART_InitStructure.USART_BaudRate = baud_rate;
    /* USART字长 */
    USART_InitStructure.USART_WordLength = USART_WordLength_8b; // 8个数据位
    /* USART停止位个数 */
    USART_InitStructure.USART_StopBits = USART_StopBits_1; // 1个停止位
    /* 奇偶校验 */
    USART_InitStructure.USART_Parity = USART_Parity_No; // 无奇偶校验
    /* RTS和CTS硬件流控制 */
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None; // 无硬件流控制
    /* USART模式 */
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx; // 收发模式

    USART_Init(USART3, &USART_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = USART3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    USART_ITConfig(USART3, USART_IT_RXNE, ENABLE); // RXNE中断使能
    USART_ITConfig(USART3, USART_IT_LBD, ENABLE);  // 断开中断使能

    /* 对检测而言 -发送固定发送 13bit的低电平 + 1bit高电平  */
    //    USART_LINBreakDetectLengthConfig( USART2, USART_LINBreakDetectLength_10b );     //LIN模式检测断开帧长度， 10bit进LBD置位
    USART_LINBreakDetectLengthConfig(USART3, USART_LINBreakDetectLength_11b); // LIN模式检测断开帧长度， 11bit进LBD置位

    USART_LINCmd(USART3, ENABLE); // 使能LIN模式
    USART_Cmd(USART3, ENABLE);    // 使能串口3

    return RX_SUCCESS;
}

/** @brief CH32V UART send data (placeholder).
 *  CH32V UART发送数据（占位）。
 *  @param data Data buffer. 数据缓冲区。
 *  @param len Length to send. 发送长度。
 *  @return rx_error_t RX_SUCCESS or RX_INVALID_PARAM. 成功或无效参数。 */
static rx_error_t ch32v_send_data(const uint8_t *data, size_t len)
{
    // TODO: Implement CH32V UART send
    // TODO: 实现CH32V UART发送
    if (data == NULL || len == 0)
        return RX_INVALID_PARAM;

    size_t i = 0;
    while (i < len)
    {
        while (USART_GetFlagStatus(USART3, USART_FLAG_TC) == RESET)
            ;
        USART_SendData(USART3, data[i]);
        i++;
    }
    return RX_SUCCESS;
}

/** @brief CH32V register RX callback (placeholder).
 *  CH32V注册接收回调（占位）。
 *  @param cb Callback for received byte. 接收字节回调。
 *  @return rx_error_t RX_SUCCESS. 成功。 */
static rx_error_t ch32v_register_rx_cb(void (*cb)(uint8_t byte))
{
    // TODO: Implement
    // TODO: 实现
    g_rx_byte_cb = cb;
    return RX_SUCCESS;
}

/** @brief CH32V register break callback (placeholder).
 *  CH32V注册Break回调（占位）。
 *  @param cb Callback for break event. Break事件回调。
 *  @return rx_error_t RX_SUCCESS. 成功。 */
static rx_error_t ch32v_register_break_cb(void (*cb)(void))
{
    // TODO: Implement
    // TODO: 实现
    g_break_cb = cb;
    return RX_SUCCESS;
}

/** @brief CH32V UART deinitialization (placeholder).
 *  CH32V UART销毁（占位）。
 *  @return rx_error_t RX_SUCCESS. 成功。 */
static rx_error_t ch32v_uart_deinit(void)
{
    // TODO: Implement
    // TODO: 实现
    g_rx_byte_cb = NULL;
    g_break_cb = NULL;
    return RX_SUCCESS;
}

/** @brief CH32V UART IRQ handler (placeholder).
 *  CH32V UART中断处理（占位）。
 *  @note User must define IRQ name and implement.
 *        用户需定义IRQ名称并实现。 */
void USART3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void USART3_IRQHandler(void)
{
    // TODO: Implement CH32V IRQ handling
    // TODO: 实现CH32V中断处理
    uint8_t res;
    if (USART_GetITStatus(USART3, USART_IT_LBD) != RESET)
    {
        Rx_Break_Flag = 1;
        USART_ClearITPendingBit(USART3, USART_IT_LBD);
        if (g_break_cb != NULL)
        {
            g_break_cb();
        }
    }
    else if (USART_GetITStatus(USART3, USART_IT_RXNE) != RESET)
    {
        res = USART_ReceiveData(USART3);
        USART_ClearITPendingBit(USART3, USART_IT_RXNE);
        if (g_rx_byte_cb != NULL)
        {
            g_rx_byte_cb(res);
        }
    }
}

static const UartOps ch32v_uart_ops = {
    .init = ch32v_uart_init,
    .send_data = ch32v_send_data,
    .register_rx_cb = ch32v_register_rx_cb,
    .register_break_cb = ch32v_register_break_cb,
    .deinit = ch32v_uart_deinit};

#endif // LIN_PORT_MCU_CH32V

/** @brief Get UART operations interface.
 *  获取UART操作接口。
 *  @return const UartOps* Pointer to operations based on MCU. 根据MCU的操作指针。
 *  @note Compilation error if no MCU defined. 如果未定义MCU，触发编译错误。 */
const UartOps *lin_port_get_uart_ops(void)
{
#if LIN_PORT_MCU_STM32
    return &stm32_uart_ops;
#elif LIN_PORT_MCU_CH32V
    return &ch32v_uart_ops;
#else
#error "No MCU defined for lin_port. Define LIN_PORT_MCU_STM32 or LIN_PORT_MCU_CH32V."
#endif
}
