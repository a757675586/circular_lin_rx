/**
 * @file lin_protocol.h
 * @brief LIN协议定义 / LIN protocol definitions.
 * @author [Your Name] / [您的姓名]
 * @date 2025-10-28
 * @version 1.0
 * @details 定义LIN协议结构体、枚举、函数 / Defines LIN structures, enums, functions.
 * @note 依赖lin_port.h提供UART接口 / Depends on lin_port.h for UART interface.
 */

#ifndef LIN_PROTOCOL_H
#define LIN_PROTOCOL_H

#include "circular_rx_driver.h"
#include "lin_port.h"
#include <stdio.h>

/** @brief LIN buffer size.
 *  LIN缓冲区大小。 */
#define LIN_BUFF_SIZE 8

/** @brief LIN type size (buffer + extra).
 *  LIN类型大小（缓冲区 + 额外字节）。 */
#define LIN_TYPE_SIZE (LIN_BUFF_SIZE + 4)

/** @brief LIN message type enumeration.
 *  LIN消息类型枚举。 */
typedef enum
{
    LIN_MSG_TYPE_RX = 0,      /*!< Receive message. 接收消息。 */
    LIN_MSG_TYPE_TX = 1,      /*!< Transmit message. 发送消息。 */
    LIN_MSG_TYPE_TX_EVENT = 2 /*!< Event-triggered transmit. 事件触发发送。 */
} LinMessageType_t;

/** @brief LIN checksum type enumeration.
 *  LIN校验和类型枚举。 */
typedef enum
{
    LIN_CHECKSUM_CLASSIC = 0, /*!< Classic checksum (data only). 标准校验（仅数据）。 */
    LIN_CHECKSUM_ENHANCED = 1 /*!< Enhanced checksum (PID + data). 增强校验（PID + 数据）。 */
} lin_checksum_t;

/** @brief Color control command enumeration.
 *  颜色控制命令枚举。 */
typedef enum
{
    CMD_COLOR_CTRL_XYY = 0x00,       /**< CIE 1931 XY + Y brightness.
                                      *   CIE 1931 XY + Y 亮度。 */
    CMD_COLOR_CTRL_HSL = 0x01,       /**< HSL color space.
                                      *   HSL 色彩空间。 */
    CMD_COLOR_CTRL_RGBL = 0x02,      /**< RGB + Luminance.
                                      *   RGB + 亮度。 */
    CMD_COLOR_CTRL_RGB = 0x03,       /**< Raw RGB values.
                                      *   原始 RGB 值。 */
    CMD_COLOR_CTRL_PWM = 0x04,       /**< Direct PWM duty.
                                      *   直接 PWM 占空比。 */
    CMD_COLOR_CTRL_LUV = 0x05,       /**< CIE 1976 L*u*v*.
                                      *   CIE 1976 L*u*v*。 */
    CMD_COLOR_CTRL_XYY_EXT = 0x06,   /**< Extended XY + Y.
                                      *   扩展 XY + Y。 */
    CMD_COLOR_CTRL_XY_ABS_Y = 0x07,  /**< XY + absolute Y.
                                      *   XY + 绝对 Y。 */
    CMD_COLOR_CTRL_ABS_L_UV = 0x08,  /**< Absolute L + UV.
                                      *   绝对 L + UV。 */
    CMD_COLOR_CTRL_sRGB_ABS_L = 0x09 /**< Absolute L in sRGB.
                                      *   sRGB 绝对 L。 */
} ColorCtrlCommand_t;

/** @brief LIN device frame structure.
 *  LIN设备帧结构体。 */
typedef struct
{
    uint8_t frame_id;          /*!< Frame ID (6-bit). 帧ID（6位）。 */
    LinMessageType_t msg_type; /*!< Message type (RX/TX/TX_EVENT). 消息类型。 */
    uint8_t checksum;          /*!< Checksum type (classic/enhanced). 校验和类型。 */
    uint8_t length;            /*!< Data length in bytes. 数据字节长度。 */
    union
    {
        uint8_t data[LIN_BUFF_SIZE];        /*!< Data buffer. 数据缓冲区。 */
        uint16_t data16[LIN_BUFF_SIZE / 2]; /*!< 16-bit data view. 16位数据视图。 */
        uint32_t data32[LIN_BUFF_SIZE / 4]; /*!< 32-bit data view. 32位数据视图。 */
    };
    uint8_t responseValid;                   /*!< Response validity flag. 响应有效标志。 */
    uint8_t frameIsValid;                    /*!< Frame validity flag. 帧有效标志。 */
    uint8_t eventTriggered;                  /*!< Event trigger flag for TX_EVENT. 事件触发标志。 */
    uint8_t linkedEventTriggerFidTableIndex; /*!< Linked FID index. 关联FID索引。 */
} LIN_Device_Frame_t;

/** @brief Color control frame union (payload mapping).
 *  颜色控制帧联合体（载荷映射）。 */
typedef union
{
    /* 公共头：nodeAddress + channel(4) + command(4) */
    struct
    {
        uint8_t nodeAddress; /**< Node address. 节点地址。 */
        uint8_t channel : 4; /**< Channel ID. 通道ID。 */
        uint8_t command : 4; /**< Command enum. 命令枚举。 */
    };

    /* 0x00: CIE 1931 XY + Y + Time */
    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint16_t x;             /**< CIE 1931 x coordinate. 坐标x。 */
        uint16_t y;             /**< CIE 1931 y coordinate. 坐标y。 */
        uint8_t Y;              /**< Y brightness (0-255). Y亮度。 */
        uint8_t transitionTime; /**< Transition time, 100 ms/count. 过渡时间，100ms/步。 */
    } ColorXY;

    /* 0x01: HSL + Time */
    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint16_t hue;           /**< Hue (0-360° scaled). 色相（0-360°缩放）。 */
        uint8_t saturation;     /**< Saturation (0-255). 饱和度。 */
        uint8_t level;          /**< Level (0-255). 亮度。 */
        uint8_t transitionTime; /**< 100 ms/count. 100ms/步。 */
    } ColorHSL;

    /* 0x02: RGB + Level + Time */
    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint8_t red;            /**< Red (0-255). 红色。 */
        uint8_t green;          /**< Green (0-255). 绿色。 */
        uint8_t blue;           /**< Blue (0-255). 蓝色。 */
        uint8_t level;          /**< Master level (0-255). 主亮度。 */
        uint8_t transitionTime; /**< 100 ms/count. 100ms/步。 */
    } ColorRGBL;

    /* 0x03: Raw RGB + Time */
    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint8_t red;            /**< Red (0-255). 红色。 */
        uint8_t green;          /**< Green (0-255). 绿色。 */
        uint8_t blue;           /**< Blue (0-255). 蓝色。 */
        uint8_t transitionTime; /**< 100 ms/count. 100ms/步。 */
    } ColorRGB;

    /* 0x04: Direct PWM duty + Time */
    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint8_t red;            /**< PWM duty R (0-255). PWM占空比R。 */
        uint8_t green;          /**< PWM duty G (0-255). PWM占空比G。 */
        uint8_t blue;           /**< PWM duty B (0-255). PWM占空比B。 */
        uint8_t transitionTime; /**< 100 ms/count. 100ms/步。 */
    } ColorPWM;

    /* 0x05: CIE 1976 L*u*v* + Time */
    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint16_t u;             /**< CIE 1976 u'. 坐标u'。 */
        uint16_t v;             /**< CIE 1976 v'. 坐标v'。 */
        uint8_t level;          /**< Master level (0-255). 主亮度。 */
        uint8_t transitionTime; /**< 100 ms/count. 100ms/步。 */
    } ColorLUV;

    /* 0x06-0x09: 扩展格式（XY/Y/强度等） */
    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint16_t x; /**< X coordinate. 坐标X。 */
        uint16_t y; /**< Y coordinate. 坐标Y。 */
        uint16_t Y; /**< Absolute Y intensity. 绝对Y强度。 */
    } ColorXY_EXT;

    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint16_t x;         /**< X coordinate. 坐标X。 */
        uint16_t y;         /**< Y coordinate. 坐标Y。 */
        uint16_t intensity; /**< Absolute intensity. 绝对强度。 */
    } ColorXY_Intensity;

    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint16_t u;         /**< U coordinate. 坐标U。 */
        uint16_t v;         /**< V coordinate. 坐标V。 */
        uint16_t intensity; /**< Absolute intensity. 绝对强度。 */
    } ColorIntensity_UV;

    struct
    {
        uint8_t nodeAddress;
        uint8_t channel : 4;
        uint8_t command : 4;
        uint8_t red;        /**< sRGB red. sRGB红。 */
        uint8_t green;      /**< sRGB green. sRGB绿。 */
        uint8_t blue;       /**< sRGB blue. sRGB蓝。 */
        uint8_t reserved;   /**< Reserved. 保留。 */
        uint16_t intensity; /**< Absolute intensity. 绝对强度。 */
    } ColorSRGB_Intensity;

    /* 原始数据缓冲区（fallback） */
    uint8_t data[LIN_BUFF_SIZE]; /**< Raw data buffer. 原始数据缓冲区。 */
} ColorCtrlFrame_t;

/** @brief Default LINs FID table size.
 *  默认LINs FID表大小。 */
#define DEFAULT_LINS_FID_SIZE 5

/** @brief FID table indices.
 *  FID表索引。 */
#define FID_COLOR_CTRL_INDEX 0
#define FID_STATUS_FRAME_INDEX 1
#define USER_DATA_REPORT_INDEX 2
#define EVENT_TRIGGERED_INDEX 3
#define FID_COMMAND_CTRL_INDEX 4

/** @brief FID values.
 *  FID值。 */
#define FID_COLOR_CTRL 0x28
#define FID_STATUS_FRAME 0x2C
#define USER_DATA_REPORT 0x3D
#define EVENT_TRIGGER_DATA_REPORT 0x29
#define FID_COMMAND_CTRL 0x30

/** @brief LIN state enumeration.
 *  LIN状态枚举。 */
typedef enum
{
    LIN_IDLE,     /*!< Idle state, waiting for synch. 空闲状态，等待同步。 */
    LIN_SYNCH,    /*!< Synch byte received. 收到同步字节。 */
    LIN_PID,      /*!< PID byte received. 收到PID字节。 */
    LIN_DATA,     /*!< Receiving data bytes. 接收数据字节。 */
    LIN_CHECKSUM, /*!< Receiving checksum. 接收校验和。 */
    LIN_COMPLETE  /*!< Frame complete. 帧完成。 */
} lin_state_t;

/** @brief LIN log levels for debugging.
 *  LIN日志级别用于调试。 */
typedef enum
{
    LIN_LOG_OFF = 0,     /*!< No logging. 无日志。 */
    LIN_LOG_ERROR = 1,   /*!< Error messages. 错误消息。 */
    LIN_LOG_WARNING = 2, /*!< Warning messages. 警告消息。 */
    LIN_LOG_INFO = 3,    /*!< Information messages. 信息消息。 */
    LIN_LOG_DEBUG = 4    /*!< Debug messages. 调试消息。 */
} LinLogLevel;

/** @brief Global log level for LIN module.
 *  LIN模块全局日志级别。 */
#define LIN_LOG_LEVEL LIN_LOG_INFO

/** @brief LIN logging macro.
 *  LIN日志宏。
 *  @param level Log level (LIN_LOG_OFF, LIN_LOG_ERROR, etc.). 日志级别。
 *  @param ... Format string and arguments for printf. 格式化字符串和参数。
 */
#define LIN_LOG(level, ...)           \
    do                                \
    {                                 \
        if (LIN_LOG_LEVEL >= (level)) \
        {                             \
            printf(__VA_ARGS__);      \
        }                             \
    } while (0)

/** @brief Time base callback type.
 *  时间基准回调类型。
 *  @return Current time in milliseconds. 当前时间（毫秒）。 */
typedef uint32_t (*get_time_ms_cb_t)(void);

/** @brief LIN context structure.
 *  LIN上下文结构体。 */
typedef struct
{
    const UartOps *uart_ops;              /*!< UART operations interface. UART操作接口。 */
    volatile uint8_t *break_flag;         /*!< Break detection flag. Break检测标志。 */
    lin_state_t state;                    /*!< Current LIN state. 当前LIN状态。 */
    uint8_t frame[LIN_TYPE_SIZE];         /*!< Frame buffer (synch+PID+data+CS). 帧缓冲区。 */
    size_t frame_len;                     /*!< Current frame length. 当前帧长度。 */
    size_t data_idx;                      /*!< Data byte index. 数据字节索引。 */
    uint8_t pid;                          /*!< Current PID. 当前PID。 */
    uint8_t checksum;                     /*!< Running checksum. 运行校验和。 */
    uint32_t timeout_tick;                /*!< Timeout counter (ms). 超时计数（毫秒）。 */
    size_t buf_offset;                    /*!< Buffer processing offset. 缓冲区处理偏移。 */
    LIN_Device_Frame_t *frame_table;      /*!< FID configuration table. FID配置表。 */
    uint8_t tx_buffer[LIN_BUFF_SIZE + 1]; /*!< TX buffer (data+CS). 发送缓冲区。 */
    size_t tx_idx;                        /*!< TX buffer index. 发送缓冲区索引。 */
    size_t tx_len;                        /*!< TX data length. 发送数据长度。 */
    get_time_ms_cb_t get_time_ms;         /*!< Time base callback. 时间基准回调。 */
} LinContext;

/** @brief Initialize LIN protocol context.
 *  初始化LIN协议上下文。
 *  @param ctx LIN context pointer. LIN上下文指针。
 *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
rx_error_t lin_init(void *ctx);

/** @brief Receive a single byte.
 *  接收单个字节。
 *  @param ctx LIN context pointer. LIN上下文指针。
 *  @param byte Received byte. 接收的字节。
 *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
rx_error_t lin_receive_byte(void *ctx, uint8_t byte);

/** @brief Process buffered data.
 *  处理缓冲数据。
 *  @param ctx LIN context pointer. LIN上下文指针。
 *  @param data Input data buffer. 输入数据缓冲区。
 *  @param len Data length. 数据长度。
 *  @param processed Number of bytes processed. 已处理字节数。
 *  @return rx_error_t RX_SUCCESS or error code. 成功或错误码。 */
rx_error_t lin_process_data(void *ctx, uint8_t *data, size_t len,
                            size_t *processed);

/** @brief Deinitialize LIN context.
 *  销毁LIN上下文。
 *  @param ctx LIN context pointer. LIN上下文指针。 */
void lin_deinit(void *ctx);

/** @brief Handle subscribed commands.
 *  处理订阅的命令。
 *  @param frame LIN frame to handle. 要处理的LIN帧。 */
void UnconditionalSubscribedCmdsHandle(LIN_Device_Frame_t const *frame);

/** @brief Handle published commands in ISR.
 *  在中断中处理发布的命令。
 *  @param frame LIN frame to fill. 要填充的LIN帧。 */
void UnconditionalPublishedCmdsISR(LIN_Device_Frame_t *const frame);

/** @brief Handle color-control commands from LIN frame.
 *  根据LIN帧解析并执行颜色控制命令。
 *  @param frame  Constant pointer to the received LIN frame.
 *              接收到的LIN帧常量指针。
 *  @return None.
 *  @note   仅在完整帧接收后调用，用户可在此添加LED/RGB控制逻辑。
 */
void APPL_HandleColorControlCommands(LIN_Device_Frame_t const *frame);

/** @brief Calculate LIN checksum.
 *  计算LIN校验和。
 *  @param pid Protected ID. 保护ID。
 *  @param data Data buffer. 数据缓冲区。
 *  @param length Data length. 数据长度。
 *  @param type Checksum type (classic/enhanced). 校验和类型。
 *  @return Calculated checksum. 计算的校验和。 */
uint8_t lin_crc8_enhanced(uint8_t pid, uint8_t *data, uint8_t length,
                          lin_checksum_t type);

/** @brief Get frame configuration by PID.
 *  根据PID获取帧配置。
 *  @param pid Protected ID. 保护ID。
 *  @param table FID table. FID表。
 *  @param size Table size. 表大小。
 *  @return Pointer to frame config or NULL. 帧配置指针或NULL。 */
LIN_Device_Frame_t *get_frame_config(uint8_t pid,
                                     LIN_Device_Frame_t *table,
                                     size_t size);

/** @brief Send LIN response.
 *  发送LIN响应。
 *  @param lin LIN context. LIN上下文。
 *  @param config Frame configuration. 帧配置。 */
void lin_send_response(LinContext *lin, LIN_Device_Frame_t *config);

/** @brief Set time base callback.
 *  设置时间基准回调。
 *  @param ctx LIN context. LIN上下文。
 *  @param cb Time base callback function. 时间基准回调函数。 */
void set_time_base(LinContext *ctx, get_time_ms_cb_t cb);

#endif // LIN_PROTOCOL_H
