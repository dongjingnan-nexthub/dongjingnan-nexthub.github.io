---
title: 恩智浦 MCXA153 无感 AM32 电调
date: 2026-12-26 12:00:00
categories:
  - 电机驱动
tags:
  - MCXA153
  - AM32
  - BLDC
project: true
comments: true
permalink: projects/mcxa153-am32/
cover_image: /img/articles/mcxa153-bemf/board.jpg
board_focus: "51%"
cover_caption: MCXA153VFM 电调实物 · 上方为信号排针与控制电路，下方为三组半桥
summary: 面向智能车的六步无感电调，支持 PWM、DShot 和 AM32 网页调参。附原理图、PCB、BOM、HEX 固件入口与上游源码导读。
---
这块电调用 MCXA153VFM 运行 AM32。照片中下半部分的六只功率管组成三组半桥，底部三个焊盘接电机。控制器从浮空相的反电动势判断转子位置，省去了外接编码器和位置传感器线束。

**[打开立创开源工程 · 原理图、PCB、BOM 和固件](https://oshwhub.com/pessenger/project_bvyiavdv)** · [查看 AM32 上游源码](https://github.com/am32-firmware/AM32/tree/86cf1e55e56c7e7e622d01ba6855905504f15105)

<!-- more -->

## 原理图和固件在哪里？

立创项目名为「基于恩智浦主控的电调」。设计图页签里这张板的名称写作 `MXCA153`，核对 BOM 可见 U1 为 **MCXA153VFM**。

| 要找的资料 | 在立创工程中打开 |
| --- | --- |
| 原理图与 PCB | 设计图 → P1、PCB1 |
| 器件选型与封装 | BOM → U1 以及各外围器件 |
| 含引导程序的固件 | 附件 → `AM32_A153VFM_CURRENT_BOOT_APP.hex` |
| 应用固件 | 附件 → `AM32_CUSTOM_A153VFM.hex` |

两份 HEX 都是编译产物。本文链接的 C 源码来自 AM32 上游 A153 实现，用于跟读外设和控制逻辑，不保证直接编译得到同一份自定义固件。复刻前请核对板型、引导程序、应用起始地址和引脚定义。项目署名、许可与使用限制见[原工程说明](https://oshwhub.com/pessenger/project_bvyiavdv)。

## 沿信号走一遍

[![AM32 输入、反电动势、功率输出及采样路径](/img/articles/am32-mcxa153vfm-control.svg)](/img/articles/am32-mcxa153vfm-control.svg)

读原理图时可以从上方三针接口开始。PWM 或 DShot 输入经 P1.2 进入 CTIMER0，边沿计数通过 DMA 搬入缓冲区，再交给协议解码。调参时沿用 AM32 网页上位机。

电机转起来后，当前扇区决定哪一相浮空。比较器选中这一路，与公共参考比较。确认过零后，CTIMER2 的计数用于估计间隔，CTIMER1 安排下一次换相。FlexPWM 在对应的半桥上更新输出。启动时反电动势很小，需要先让转子建立速度，之后才能依靠连续的过零信号接管。

把程序和电路对起来读，可以从这三处开始：

- [比较器选路与极性](https://github.com/am32-firmware/AM32/blob/86cf1e55e56c7e7e622d01ba6855905504f15105/Mcu/a153/Src/comparator.c) 解决的是看哪一相、哪一个边沿。
- [计时器初始化](https://github.com/am32-firmware/AM32/blob/86cf1e55e56c7e7e622d01ba6855905504f15105/Mcu/a153/Src/timers.c) 决定了输入捕获和换相延时的计时单位。
- [公共控制流程](https://github.com/am32-firmware/AM32/blob/86cf1e55e56c7e7e622d01ba6855905504f15105/Src/main.c) 中的 `interruptRoutine()` 和 `PeriodElapsedCallback()` 把过零检测、等待与换相连起来。

## 样机已经测到哪一步？

按 10 月 28 日更新的[项目记录](https://oshwhub.com/pessenger/project_bvyiavdv)，样机已完成运行与轻载测试，试过的多款电机覆盖 **800～8000 KV**。这里的 KV 是电机转速常数，不能用它表示电调带载能力，也不能据此保证区间内每款电机都能直接匹配。

其中一次轻载运行使用了 **3 × 1 μF** 的精简电容配置。这是特定样机的测试条件。更长的电源线、更大的负载电流和快速减速都会影响母线瞬态，不能把这组容量直接作为其他系统的选型建议。持续电流、效率和温升仍需单独测试。

## 进一步阅读

- [移植记录：输入捕获、FlexPWM、ADC 和 Flash](/articles/am32-mcxa153vfm-esc-port/)
- [换相时序：一次过零后为什么还要等 375 μs？](/articles/mcxa153-am32-bemf-timing/)
- [另一套反馈方案：MKV30 单轴有感 FOC 驱动板](/projects/mkv30-foc/)
