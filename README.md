# LIN协议实现 / LIN Protocol Implementation

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-STM32%20%7C%20CH32V-green)](https://github.com)
[![Language](https://img.shields.io/badge/language-C-yellow)](https://github.com)

> 高可移植性 LIN 协议栈 · 支持 STM32 & CH32V · 桥接模式解耦 · 中断安全 · 调试友好

---

## 目录

- [背景](#背景)
- [特性](#特性)
- [安装](#安装)
- [使用](#使用)
- [API](#api)
- [配置](#配置)
- [日志](#日志)
- [维护者](#维护者)
- [贡献](#贡献)
- [许可](#许可)

---

## 背景

LIN（Local Interconnect Network）是一种低成本、主从式串行通信协议，广泛应用于汽车电子（如车灯、座椅、传感器）。

本项目目标：  
提供 **清晰、可移植、可扩展** 的 LIN 协议栈，适用于资源受限的嵌入式系统。

### 核心设计理念

- **硬件抽象层（HAL）**：`UartOps` 接口屏蔽 MCU 差异  
- **桥接模式解耦**：`RxDriver` 仅缓冲，`LinContext` 处理协议  
- **中断安全**：中断中仅写缓冲区或置位标志  
- **调试友好**：多级别日志 + 状态机可视化

---

## 特性

| 特性 | 说明 |
|------|------|
| 经典/增强校验和 | `lin_crc8_classic()` / `lin_crc8_enhanced()` |
| 无条件帧 & 事件触发帧 | 完整支持 LIN 2.x 规范 |
| 环形缓冲区 | 最大 256 字节，防溢出 |
| 静态内存池 | 无 `malloc`，适合裸机 |
| 中断驱动接收 | 主循环轮询处理 |
| Break 场检测 | 自动同步从机 |
| 颜色控制框架 | 支持 CIE XY / HSL / RGBL / PWM |
| 多 FID 配置表 | 编译时灵活配置 |
| MCU 编译切换 | `#define LIN_PORT_MCU_STM32` 或 `CH32V` |

---

## 安装

### 环境要求

| MCU | IDE | 依赖库 |
|-----|-----|--------|
| STM32 | STM32CubeIDE / Keil | STM32 HAL |
| CH32V | MounRiver / Keil | CH32V 标准库 |

### 编译配置（必须）

```c
// 在 lin_port.h 或编译选项中定义其一
#define LIN_PORT_MCU_STM32 1
// 或
#define LIN_PORT_MCU_CH32V 1

```
## 集成文件
```c
// 未定义或多定义将导致 编译失败
lin_port.h, lin_port.c
lin_protocol.h, lin_protocol.c
circular_rx_driver.h, circular_rx_driver.c
main.c
```
## 使用
### 1. 初始化流程
```c
int main(void)
{
    const UartOps *uart = lin_port_get_uart_ops();
    uart->init(19200);

    g_lin_ctx.uart_ops = uart;
    g_lin_ctx.break_flag = &Rx_Break_Flag;
    set_time_base(&g_lin_ctx, get_time_ms);

    rx_driver_init(&g_lin_driver, 256, &lin_cb, &g_lin_ctx);

    uart->register_rx_cb(rx_byte_callback);
    uart->register_break_cb(por_break_callback);

    printf("[MAIN] LIN initialized\n");

    while (1) {
        if (rx_driver_available(&g_lin_driver) > 0)
            rx_driver_process(&g_lin_driver);
    }
}
```
### 2.中断服务（CH32V 示例）
```c
void USART3_IRQHandler(void)
{
    if (USART_GetITStatus(USART3, USART_IT_LBD))
    {
        Rx_Break_Flag = 1;
        USART_ClearITPendingBit(USART3, USART_IT_LBD);
        if (g_break_cb) g_break_cb();
    }
    else if (USART_GetITStatus(USART3, USART_IT_RXNE))
    {
        uint8_t byte = USART_ReceiveData(USART3);
        USART_ClearITPendingBit(USART3, USART_IT_RXNE);
        if (g_rx_byte_cb) g_rx_byte_cb(byte);
    }
}
```
### 3. 回调函数
```c
void rx_byte_callback(uint8_t byte) {
    rx_driver_receive(&g_lin_driver, byte);
}

void por_break_callback(void) {
    // 可选：记录 Break 时间戳
}
```
## API

### LIN 协议核心函数

| 函数 | 描述 |
|------|------|
| `lin_init(void *ctx)` | 初始化 LIN 状态机，清除缓冲区和状态标志 |
| `lin_receive_byte(void *ctx, uint8_t byte)` | 从机接收单个字节，驱动状态机流转 |
| `lin_process_data(RxDriver *driver)` | 主循环中批量处理环形缓冲区数据 |
| `lin_deinit(void *ctx)` | 释放资源，重置上下文 |
| `uint8_t lin_crc8_classic(const uint8_t *data, uint8_t len)` | 计算经典校验和（不包含 ID） |
| `uint8_t lin_crc8_enhanced(const uint8_t *data, uint8_t len, uint8_t pid)` | 计算增强校验和（包含 PID） |

### 接收驱动 API

```c
// 初始化驱动
void rx_driver_init(RxDriver *drv, uint16_t size, LinCallback cb, void *ctx);

// 接收字节（中断安全）
void rx_driver_receive(RxDriver *drv, uint8_t byte);

// 获取缓冲区可用字节数
uint16_t rx_driver_available(RxDriver *drv);

// 触发协议处理（主循环调用）
void rx_driver_process(RxDriver *drv);
```
## 配置
### 1. MCU 编译宏（lin_port.h）
```c
// 必须且只能定义其一
#define LIN_PORT_MCU_STM32 1
// 或
#define LIN_PORT_MCU_CH32V 1
//编译错误：未定义或多定义将导致 static assertion failed
```
### 2. FID 帧配置表（lin_port.c）
```c
LIN_Device_Frame_t UnconditionalCmdsTable[DEFAULT_LINS_FID_SIZE] = {
    [FID_COLOR_CTRL_INDEX] = {
        .frame_id     = 0x28,
        .msg_type     = LIN_MSG_TYPE_RX,
        .checksum     = LIN_CHECKSUM_CLASSIC,
        .length       = 8,
        .handler      = UnconditionalSubscribedCmdsHandle,
    },
    [FID_STATUS_INDEX] = {
        .frame_id     = 0x3C,
        .msg_type     = LIN_MSG_TYPE_TX,
        .checksum     = LIN_CHECKSUM_ENHANCED,
        .length       = 8,
    },
};
```
## 日志
```c
#define LIN_LOG_LEVEL LIN_LOG_INFO  // OFF / ERROR / WARNING / INFO / DEBUG
LIN_LOG(INFO, "[LIN] PID=0x%02X, Len=%d", pid, len);
```
## 维护者
@YourNameEmail: your.email@example.com