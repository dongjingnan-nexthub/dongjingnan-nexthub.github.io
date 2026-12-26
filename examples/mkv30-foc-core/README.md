# MKV30 FOC 电流控制核心 · 离线阅读版 1.0

董景楠（dongjingnan-nexthub） · [项目说明](https://dongjingnan-nexthub.github.io/projects/mkv30-foc/)

这是从单轴控制工程中整理出的 C 语言电流环，供 PC 离线复算。没有启动代码、外设驱动、保护状态机、功率级配置或烧录文件。不要将示例占空比直接送到真实桥臂。没有为此下载包做新的电机试验。

## 运行

使用 GCC 和标准数学库，在本目录执行：

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror foc_ctrl.c foc_math.c test_foc_ctrl.c -lm -o test_foc_ctrl
gcc -std=c11 -O2 -Wall -Wextra -Werror foc_ctrl.c foc_math.c test_limits.c -lm -o test_limits
```

PowerShell 下运行 `./test_foc_ctrl.exe` 和 `./test_limits.exe`；Linux 下运行 `./test_foc_ctrl` 和 `./test_limits`。不要定义 NDEBUG，否则 assert 测试不会执行。

- test_foc_ctrl.c 用固定电角度的 RL 模型、延迟一拍的电压和 100 μs 步长验证 d 轴斜坡跟踪。它不模拟转子、反电动势或实际功率管。
- test_limits.c 检查零电压输入拒绝、零矢量、单轴饱和、三角函数、弱磁边界和占空比范围。大电流给定只用于数学边界测试。
- foc_ctrl.h 给出数据结构与接口。先用有效配置初始化，再逐拍调用 foc_ctrl_step_ex。电流单位 A，电压 V，电角度 rad（输入前归一到一圈），电角速度 rad/s，周期 s，占空比为千分比。电流和位置须先完成校准。
- 所有指针、配置、内部状态都应有效。使用正常物理范围内的有限数，正的母线电压、采样周期与限幅值。返回 -1 时丢弃本拍结果，不得沿用旧占空比。返回 1 表示 dq 矢量限幅，未涵盖最终每相占空比裁剪。

## 与原台架版本的差别

为便于在 PC 上复算，使用标准 sqrtf，去掉无关的对数函数，增加输入检查。饱和时把剩余 q 轴电压作为上限，不再直接赋成满幅；分轴判断积分是否继续推向饱和。这避免了只有 d 轴超限时凭空引入 q 轴指令。保留了原有的小角度近似，不能据此推断高速精度。

这份代码不对应历史测试记录的固件二进制。离线回归不能替代板级时序、电流采样、过流保护和带载验证。
