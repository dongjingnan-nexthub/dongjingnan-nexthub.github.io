---
title: MKV30 单轴有感 FOC 驱动板
date: 2026-12-26 12:01:00
categories:
  - 电机驱动
tags:
  - MKV30
  - FOC
  - MT6816
project: true
comments: true
permalink: projects/mkv30-foc/
cover_image: /img/articles/mkv30-foc/board.jpg
board_focus: "35%"
cover_caption: MKV30 单轴 FOC 实物板 · 左侧为三相焊盘和功率级，右侧为两个连接器
summary: MKV30F64 + DRV8323H + MT6816，记录三相接线、电流采样和编码器反馈。附控制核心 C 源码、离线测试及台架数据。
---
这块板用磁编码器读取转子位置，在很低的转速下也能得到角度反馈。主控 MKV30F64VFM10 负责电流、速度与位置控制，DRV8323H 驱动六只 MOSFET 并放大采样电阻上的电压，MT6816 通过 SPI 提供 14 位单圈位置。

**[下载电流环源码和测试（ZIP）](/downloads/mkv30-foc-core-v1.zip)** · [查看源码目录](https://github.com/dongjingnan-nexthub/dongjingnan-nexthub.github.io/tree/source/examples/mkv30-foc-core) · [下载引脚表（CSV）](/downloads/mkv30-signals.csv) · [下载台架数据（CSV）](/downloads/mkv30-speed.csv)

<!-- more -->

## 从三相焊盘往回读原理图

照片左边的 M1、M2、M3 分别接到驱动器的 SHA、SHB、SHC。再从驱动器的输入端往前看，A 相却接到了名为 HIN3、LIN3 的网络。如果直接按网络名尾数顺序写初始化表，就会把 A、C 两相交换。

[![按原理图网表整理的 MKV30、DRV8323H、MT6816 主要信号连接](/img/articles/mkv30-foc/signals.svg)](/img/articles/mkv30-foc/signals.svg)

| 功率输出 | 栅极驱动输入 | FTM0 通道（低 / 高） | 电流反馈 |
| --- | --- | --- | --- |
| M1 · A 相 | INLA / INHA | CH0 / CH1 | SOA → PTB1 |
| M2 · B 相 | INLB / INHB | CH4 / CH5 | SOB → PTB0 |
| M3 · C 相 | INLC / INHC | CH2 / CH3 | SOC → PTE25 |

图和[引脚表](/downloads/mkv30-signals.csv)从单轴板原理图网表整理，只列主要信号，省略了电源、阻容和功率桥细节。表中的引脚编号按器件封装编号记录。芯片、外围元件和 PCB 走线还需要对照完整设计文件。

## 电流换算里容易差十倍的参数

早期原理图网表把 R48、R5、R8 标为 1 mΩ。实物照片上能看到三只 **R010**，和这版板级记录中的 **10 mΩ** 一致。这个差异会直接进入电流反馈。

按板级记录的 40 V/V 增益，1 A 电流在 10 mΩ 电阻上形成 10 mV 压差，放大后相对零点偏移 0.40 V。若把换算系数按 1 mΩ 填入，相同的 ADC 变化量就会被换算成十倍的电流。复现时先核对实装阻值、放大倍数和零电流偏置，再讨论控制器参数。

三相都有反馈引脚。10 kHz 快环为了把采样放进同一个低侧窗口，顺序读 A、B 两路，再由电流和重建 C 相。外环每 1 ms 更新一次角度与参考量，快环在相邻读数间按电角速度外推。

## 控制程序从哪里读起？

下载包只包含平台无关的电流控制部分。可以用普通电脑编译，**不能直接烧录**。板级初始化、栅极控制、保护状态机和完整上位机均未包含在内。

| 文件 | 建议观察的量 |
| --- | --- |
| `foc_ctrl.c / .h` | 两相电流怎样变成 Id、Iq，dq 电压如何限幅，再转换为三相占空比 |
| `foc_math.c / .h` | 电角度如何归约到不同象限并计算正余弦 |
| `test_foc_ctrl.c` | 固定角度 RL 仿真中的 d 轴斜坡跟踪 |
| `test_limits.c` | 单轴饱和、无效母线电压、弱磁与占空比边界 |

这里特别保留了一个回归用例。假设只有 d 轴请求超过电压圆，q 轴请求恰好为零。原台架版把剩余电压幅值直接赋给 q 轴，可能凭空引入转矩电压。公开阅读版把它改成上下限，并按各轴实际裁剪量处理积分。这个修改已在 PC 上做回归，下面的实测数据来自修改前的工程。

## 台架记录与复算

[![低速段实测，4 秒内累计位移约两圈](/img/articles/mkv30-foc/speed-30.svg)](/img/articles/mkv30-foc/speed-30.svg)

取 4 秒连续记录，累计位移为 32906 个编码器计数。按一圈 16384 个计数折算，平均机械转速为 **30.13 rpm**。另一段 1.6 秒记录按同样方法得到 **2314.22 rpm**。两段都来自磁编码器，不能直接据此推算负载转矩或额定功率。

完整的时间戳检查、跨零处理和 Python 复算示例见 [MKV30 单轴 FOC 电调：从 100 μs 电流环到 30 rpm 实测](/articles/mkv30-foc-current-loop-speed/)。如果想对照不装编码器的方案，可以看 [MCXA153 六步无感电调](/projects/mcxa153-am32/)。
