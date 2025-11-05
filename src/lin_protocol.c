/**
 * @file lin_protocol.c
 * @brief LIN协议实现 / LIN protocol implementation.
 * @author [Your Name] / [您的姓名]
 * @date 2025-10-28
 * @version 1.0
 * @details 实现LIN协议状态机、校验和、帧处理 / Implements LIN state machine, checksum, frame handling.
 * @note 使用lin_port.h的UartOps接口 / Uses UartOps from lin_port.h.
 */

#include "lin_protocol.h"
#include <string.h>
#include <stdio.h>

RxDriver g_lin_driver = {0};
LinContext g_lin_ctx = {0};

extern LIN_Device_Frame_t UnconditionalCmdsTable[DEFAULT_LINS_FID_SIZE];

/** @brief Default time base callback (stub).
 *  默认时间基准回调（桩函数）。
 *  @return Always 0, override with set_time_base. 始终返回0，使用set_time_base覆盖。 */
static uint32_t default_get_time_ms(void)
{
    return 0;
}

/** @brief Calculate LIN checksum (classic or enhanced).
 *  计算LIN校验和（标准或增强）。
 *  @param pid Protected ID (6-bit or full). 保护ID（6位或完整）。
 *  @param data Data buffer to checksum. 数据缓冲区。
 *  @param length Number of data bytes. 数据字节数。
 *  @param type Checksum type (classic/enhanced). 校验和类型。
 *  @return Calculated 8-bit checksum. 计算的8位校验和。
 *  @note Handles diagnostic frames (0x3C, 0x3D) with classic checksum.
 *        处理诊断帧（0x3C, 0x3D）使用标准校验。 */
uint8_t lin_crc8_enhanced(uint8_t pid, uint8_t *data, uint8_t length,
                          lin_checksum_t type)
{
    if (data == NULL || length > LIN_BUFF_SIZE)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null data or invalid len %u\n", length);
        return 0;
    }
    uint16_t sum = 0;

    if (pid == 0x3C || pid == 0x3D)
    {
        type = LIN_CHECKSUM_CLASSIC;
        LIN_LOG(LIN_LOG_INFO, "[LIN] Diag frame 0x%02X, force classic\n", pid);
    }

    if (type == LIN_CHECKSUM_ENHANCED)
    {
        //        sum = pid & 0x3F;
        sum = pid;
        LIN_LOG(LIN_LOG_DEBUG, "[LIN] Enhanced checksum, PID=0x%02X\n", pid);
    }
    else
    {
        LIN_LOG(LIN_LOG_DEBUG, "[LIN] Classic checksum\n");
    }

    for (uint8_t i = 0; i < length; ++i)
    {
        sum += data[i];
        if (sum > 0xFF)
        {
            sum = (sum & 0xFF) + 1;
        }
        LIN_LOG(LIN_LOG_DEBUG, "[LIN] Sum step %u: +0x%02X, sum=0x%04X\n",
                i, data[i], sum);
    }
    uint8_t checksum = (uint8_t)(~sum);
    LIN_LOG(LIN_LOG_DEBUG, "[LIN] Checksum=0x%02X\n", checksum);
    return checksum;
}

/** @brief Find frame configuration by PID.
 *  根据PID查找帧配置。
 *  @param pid Protected ID (6-bit or full). 保护ID（6位或完整）。
 *  @param table FID configuration table. FID配置表。
 *  @param size Table size. 表大小。
 *  @return Pointer to frame config or NULL if not found. 帧配置指针或NULL。 */
LIN_Device_Frame_t *get_frame_config(uint8_t pid,
                                     LIN_Device_Frame_t *table,
                                     size_t size)
{
    if (table == NULL || size == 0)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null table or zero size\n");
        return NULL;
    }
    pid &= 0x3F;
    for (size_t i = 0; i < size; ++i)
    {
        if (table[i].frame_id == pid)
        {
            LIN_LOG(LIN_LOG_DEBUG, "[LIN] Config found for PID 0x%02X at %d\n",
                    pid, i);
            return &table[i];
        }
    }
    //    LIN_LOG(LIN_LOG_WARNING, "[LIN] get_frame_config No config for PID 0x%02X\n", pid);
    return NULL;
}

/*********************************************************************
 * @fn      LIN_GetId
 *
 * @brief   Get ID.
 *
 * @param   ID - the lin ID.
 *
 * @return  PID
 */
static uint8_t LIN_getId(uint8_t ID)
{
    static const uint8_t idParityTable[64] =
        {
            0x80,
            0xC1,
            0x42,
            0x03,
            0xC4,
            0x85,
            0x06,
            0x47,
            0x08,
            0x49,
            0xCA,
            0x8B,
            0x4C,
            0x0D,
            0x8E,
            0xCF,
            0x50,
            0x11,
            0x92,
            0xD3,
            0x14,
            0x55,
            0xD6,
            0x97,
            0xD8,
            0x99,
            0x1A,
            0x5B,
            0x9C,
            0xDD,
            0x5E,
            0x1F,
            0x20,
            0x61,
            0xE2,
            0xA3,
            0x64,
            0x25,
            0xA6,
            0xE7,
            0xA8,
            0xE9,
            0x6A,
            0x2B,
            0xEC,
            0xAD,
            0x2E,
            0x6F,
            0xF0,
            0xB1,
            0x32,
            0x73,
            0xB4,
            0xF5,
            0x76,
            0x37,
            0x78,
            0x39,
            0xBA,
            0xFB,
            0x3C,
            0x7D,
            0xFE,
            0xBF,
        };
    return idParityTable[ID];
}

/** @brief Send LIN response for TX or TX_EVENT messages.
 *  为TX或TX_EVENT消息发送LIN响应。
 *  @param lin LIN context. LIN上下文。
 *  @param config Frame configuration. 帧配置。 */
void lin_send_response(LinContext *lin, LIN_Device_Frame_t *config)
{
    if (lin == NULL || config == NULL || lin->uart_ops == NULL ||
        lin->uart_ops->send_data == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Invalid param in send_response\n");
        return;
    }

    if (config->msg_type == LIN_MSG_TYPE_TX ||
        (config->msg_type == LIN_MSG_TYPE_TX_EVENT && config->eventTriggered))
    {
        UnconditionalPublishedCmdsISR(config);
        if (config->length > LIN_BUFF_SIZE)
        {
            LIN_LOG(LIN_LOG_ERROR, "[LIN] Invalid length %u\n", config->length);
            return;
        }
        memcpy(lin->tx_buffer, config->data, config->length);
        uint8_t cs = lin_crc8_enhanced(config->frame_id, lin->tx_buffer,
                                       config->length, config->checksum);
        lin->tx_buffer[config->length] = cs;
        lin->tx_len = config->length + 1;
        lin->tx_idx = 0;

        LIN_LOG(LIN_LOG_DEBUG, "[LIN] Sending response, len=%d\n", lin->tx_len);

        rx_error_t err = lin->uart_ops->send_data(lin->tx_buffer, lin->tx_len);
        if (err != RX_SUCCESS)
        {
            LIN_LOG(LIN_LOG_ERROR, "[LIN] Send failed: %d\n", err);
        }
        else
        {
            LIN_LOG(LIN_LOG_DEBUG, "[LIN] TX complete\n");
        }
        lin->tx_idx = 0;
        lin->tx_len = 0;
    }
    else
    {
        LIN_LOG(LIN_LOG_INFO, "[LIN] No TX for PID 0x%02X, type=%u, triggered=%u\n",
                lin->pid, config->msg_type, config->eventTriggered);
    }
}

/** @brief Initialize LIN protocol context.
 *  初始化LIN协议上下文。
 *  @param ctx LIN context pointer. LIN上下文指针。
 *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
rx_error_t lin_init(void *ctx)
{
    if (ctx == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null ctx in init\n");
        return RX_INVALID_PARAM;
    }
    LinContext *lin = (LinContext *)ctx;
    if (lin->uart_ops == NULL || lin->uart_ops->init == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null UART ops in init\n");
        return RX_INVALID_PARAM;
    }

    rx_error_t err = lin->uart_ops->init(19200);
    if (err != RX_SUCCESS)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] UART init failed: %d\n", err);
        return err;
    }

    lin->state = LIN_IDLE;
    lin->frame_len = 0;
    lin->data_idx = 0;
    lin->checksum = 0;
    lin->timeout_tick = 0;
    lin->buf_offset = 0;
    lin->tx_idx = 0;
    lin->tx_len = 0;
    lin->get_time_ms = default_get_time_ms;
    memset(lin->tx_buffer, 0, sizeof(lin->tx_buffer));
    memset(lin->frame, 0, sizeof(lin->frame));
    lin->frame_table = UnconditionalCmdsTable;
    LIN_LOG(LIN_LOG_INFO, "[LIN] Initialized\n");
    return RX_SUCCESS;
}

/** @brief Receive a single LIN byte.
 *  接收单个LIN字节。
 *  @param ctx LIN context pointer. LIN上下文指针。
 *  @param byte Received byte. 接收的字节。
 *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
rx_error_t lin_receive_byte(void *ctx, uint8_t byte)
{
    if (ctx == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null ctx in receive_byte\n");
        return RX_INVALID_PARAM;
    }
    LIN_LOG(LIN_LOG_DEBUG, "[LIN] Received byte 0x%02X\n", byte);
    return RX_SUCCESS;
}

/** @brief Process buffered LIN data.
 *  处理缓冲的LIN数据。
 *  @param ctx LIN context pointer. LIN上下文指针。
 *  @param data Input data buffer. 输入数据缓冲区。
 *  @param len Data length. 数据长度。
 *  @param processed Number of bytes processed. 已处理字节数。
 *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
rx_error_t lin_process_data(void *ctx, uint8_t *data, size_t len,
                            size_t *processed)
{
    if (ctx == NULL || data == NULL || processed == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null param in process_data\n");
        return RX_INVALID_PARAM;
    }
    if (len == 0)
    {
        *processed = 0;
        return RX_BUFFER_EMPTY;
    }

    LinContext *lin = (LinContext *)ctx;
    static LIN_Device_Frame_t *config = NULL;
    LIN_LOG(LIN_LOG_INFO, "[LIN] start Process: state=%d, len=%d, offset=%d\n",
            lin->state, len, lin->buf_offset);

    LIN_LOG(LIN_LOG_DEBUG, "[LIN] Buffer content: ");
    for (size_t j = 0; j < len; j++)
        LIN_LOG(LIN_LOG_DEBUG, "%02X ", data[j]);
    LIN_LOG(LIN_LOG_DEBUG, "\n");

    size_t i = lin->buf_offset;
    while (i < len)
    {
        uint8_t byte = data[i];
        LIN_LOG(LIN_LOG_DEBUG, "[LIN] Byte 0x%02X at %d, state=%d\n",
                byte, i, lin->state);
        lin->timeout_tick = lin->get_time_ms();
        if (lin->timeout_tick > 200)
        {
            LIN_LOG(LIN_LOG_WARNING, "[LIN] Timeout, reset to IDLE\n");
            lin->state = LIN_IDLE;
            lin->buf_offset = i;
            lin->frame_len = 0;
            lin->checksum = 0;
            lin->tx_idx = 0;
            lin->tx_len = 0;
            *processed = i;
            return RX_BUFFER_EMPTY;
        }

        switch (lin->state)
        {
        case LIN_IDLE:
        case LIN_SYNCH:
            if (byte == 0x55)
            {
                lin->state = LIN_PID;
                if (lin->frame_len == 0)
                {
                    lin->frame[0] = byte;
                    lin->frame_len = 1;
                }
                lin->timeout_tick = 0;
                LIN_LOG(LIN_LOG_DEBUG, "[LIN] Valid synch 0x55, to PID\n");
            }
            else
            {
                lin->state = LIN_IDLE;
                LIN_LOG(LIN_LOG_WARNING, "[LIN] Invalid synch 0x%02X\n", byte);
            }
            ++i;
            break;
        case LIN_PID:
            lin->pid = byte;
            lin->frame[lin->frame_len] = byte;
            ++lin->frame_len;
            if (lin->frame_len > LIN_TYPE_SIZE)
                lin->frame_len = LIN_TYPE_SIZE;
            lin->checksum += byte;
            config = get_frame_config(lin->pid, lin->frame_table,
                                      DEFAULT_LINS_FID_SIZE);
            if (config != NULL)
            {
                lin->data_idx = 0;
                if (config->msg_type == LIN_MSG_TYPE_TX ||
                    config->msg_type == LIN_MSG_TYPE_TX_EVENT)
                {
                    lin->frame_len = 0;
                    lin->checksum = 0;
                    LIN_LOG(LIN_LOG_INFO, "[LIN] TX response sent\n");
                }
                else
                {
                    lin->state = (config->length == 0) ? LIN_CHECKSUM : LIN_DATA;
                }
                LIN_LOG(LIN_LOG_DEBUG, "[LIN] PID=0x%02X, len=%u, state=%d\n",
                        lin->pid, config->length, lin->state);
            }
            else
            {
                lin->state = LIN_IDLE;
                lin->frame_len = 0;
                lin->checksum = 0;
                lin->tx_idx = 0;
                lin->tx_len = 0;
                LIN_LOG(LIN_LOG_WARNING, "[LIN] Unknown PID 0x%02X\n", lin->pid);
            }
            ++i;
            break;
        case LIN_DATA:
            lin->frame[lin->frame_len] = byte;
            ++lin->frame_len;
            if (lin->frame_len > LIN_TYPE_SIZE)
                lin->frame_len = LIN_TYPE_SIZE;
            lin->checksum += byte;
            ++lin->data_idx;
            //            LIN_LOG(LIN_LOG_INFO, "[LIN] Data idx=%d, len=%u, byte=0x%02X\n",
            //                    lin->data_idx, config->length, byte);
            if (lin->data_idx >= config->length)
            {
                lin->state = LIN_CHECKSUM;
                LIN_LOG(LIN_LOG_INFO, "[LIN] Data complete, to CHECKSUM\n");
            }
            ++i;
            break;
        case LIN_CHECKSUM:
            lin->frame[lin->frame_len] = byte;
            ++lin->frame_len;
            if (lin->frame_len > LIN_TYPE_SIZE)
                lin->frame_len = LIN_TYPE_SIZE;
            lin->state = LIN_COMPLETE;
            lin->timeout_tick = 0;
            LIN_LOG(LIN_LOG_INFO, "[LIN] Checksum 0x%02X, to COMPLETE\n", byte);
            ++i;
            break;
        case LIN_COMPLETE:
            if (lin->frame_len >= 4)
            {
                uint8_t local_data[LIN_BUFF_SIZE] = {0};
                size_t data_len = lin->frame_len - 3;
                if (data_len > LIN_BUFF_SIZE)
                    data_len = LIN_BUFF_SIZE;
                memcpy(local_data, lin->frame + 2, data_len);
                config = get_frame_config(lin->pid, lin->frame_table,
                                          DEFAULT_LINS_FID_SIZE);
                if (config != NULL)
                {
                    uint8_t calc_cs = lin_crc8_enhanced(lin->pid, local_data,
                                                        data_len, config->checksum);
                    if (lin->frame[lin->frame_len - 1] == calc_cs)
                    {
                        LIN_Device_Frame_t frame = {0};
                        frame.frame_id = lin->pid & 0x3F;
                        frame.msg_type = config->msg_type;
                        frame.checksum = config->checksum;
                        frame.length = config->length;
                        memcpy(frame.data, local_data, frame.length);
                        frame.responseValid = 1;
                        frame.frameIsValid = 1;
                        frame.eventTriggered = config->eventTriggered;
                        frame.linkedEventTriggerFidTableIndex =
                            config->linkedEventTriggerFidTableIndex;
                        LIN_LOG(LIN_LOG_INFO, "[LIN] CS valid, handling\n");
                        UnconditionalSubscribedCmdsHandle(&frame);
                    }
                    else
                    {
                        LIN_LOG(LIN_LOG_ERROR, "[LIN] CS fail: exp=0x%02X, got=0x%02X\n",
                                calc_cs, lin->frame[lin->frame_len - 1]);
                    }
                }
                else
                {
                    LIN_LOG(LIN_LOG_ERROR, "[LIN] 1 No config for PID 0x%02X\n", lin->pid);
                }
            }
            lin->state = LIN_IDLE;
            lin->frame_len = 0;
            lin->checksum = 0;
            break;
        }
    }
    if (lin->state == LIN_COMPLETE && lin->frame_len >= 4)
    {
        if (lin->frame_len >= 4)
        {
            uint8_t local_data[LIN_BUFF_SIZE] = {0};
            size_t data_len = lin->frame_len - 3;
            if (data_len > LIN_BUFF_SIZE)
                data_len = LIN_BUFF_SIZE;
            memcpy(local_data, lin->frame + 2, data_len);
            config = get_frame_config(lin->pid, lin->frame_table,
                                      DEFAULT_LINS_FID_SIZE);
            if (config != NULL)
            {
                uint8_t calc_cs = lin_crc8_enhanced(lin->pid, local_data,
                                                    data_len, config->checksum);
                if (lin->frame[lin->frame_len - 1] == calc_cs)
                {
                    LIN_Device_Frame_t frame = {0};
                    frame.frame_id = lin->pid & 0x3F;
                    frame.msg_type = config->msg_type;
                    frame.checksum = config->checksum;
                    frame.length = config->length;
                    memcpy(frame.data, local_data, frame.length);
                    frame.responseValid = 1;
                    frame.frameIsValid = 1;
                    frame.eventTriggered = config->eventTriggered;
                    frame.linkedEventTriggerFidTableIndex =
                        config->linkedEventTriggerFidTableIndex;
                    LIN_LOG(LIN_LOG_INFO, "[LIN] CS valid, handling\n");
                    UnconditionalSubscribedCmdsHandle(&frame);
                }
                else
                {
                    LIN_LOG(LIN_LOG_ERROR, "[LIN] CS fail: exp=0x%02X, got=0x%02X\n",
                            calc_cs, lin->frame[lin->frame_len - 1]);
                }
            }
            else
            {
                LIN_LOG(LIN_LOG_ERROR, "[LIN] 2 No config for PID 0x%02X\n", lin->pid);
            }
        }
        lin->state = LIN_IDLE;
        lin->frame_len = 0;
        lin->checksum = 0;
    }
    *processed = i;
    //    lin->buf_offset = (i < len) ? (len - i) : 0;
    lin->buf_offset = (i < len) ? i : 0;

    LIN_LOG(LIN_LOG_INFO, "[LIN] Process end: frame_len=%d, offset=%d, processed=%d\n",
            lin->frame_len, lin->buf_offset, *processed);
    return RX_SUCCESS;
}

/** @brief Deinitialize LIN context.
 *  销毁LIN上下文。
 *  @param ctx LIN context pointer. LIN上下文指针。 */
void lin_deinit(void *ctx)
{
    if (ctx == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null ctx in deinit\n");
        return;
    }
    LinContext *lin = (LinContext *)ctx;
    if (lin->uart_ops != NULL && lin->uart_ops->deinit != NULL)
    {
        lin->uart_ops->deinit();
    }
    LIN_LOG(LIN_LOG_INFO, "[LIN] Deinitialized\n");
}

/** @brief Set time base callback for LIN context.
 *  为LIN上下文设置时间基准回调。
 *  @param ctx LIN context pointer. LIN上下文指针。
 *  @param cb Time base callback function. 时间基准回调函数。 */
void set_time_base(LinContext *ctx, get_time_ms_cb_t cb)
{
    if (ctx == NULL || cb == NULL)
    {
        LIN_LOG(LIN_LOG_ERROR, "[LIN] Null param in set_time_base\n");
        return;
    }
    ctx->get_time_ms = cb;
    LIN_LOG(LIN_LOG_INFO, "[LIN] Time base set\n");
}
