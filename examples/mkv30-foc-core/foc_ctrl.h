/* 10 kHz 电流环：Clarke/Park + dq PI + 交叉解耦/反电势前馈 + 1.5Ts 角度滞后补偿 + 死区补偿 + 共模注入。纯 C，可离线测试。 */
#ifndef MKV30_FOC_CTRL_H
#define MKV30_FOC_CTRL_H

#include <stdint.h>

typedef struct {
    float kp;         /* V/A */
    float ki;         /* V/(A*s) */
    float vmax;       /* dq 电压圆限幅，V */
    float ts;         /* 控制周期，s */
    float v_dt;       /* 死区补偿电压幅值，V（0 表示关闭） */
    float ls;         /* 相电感 H，用于 dq 轴交叉解耦（0 表示关闭） */
    float psi_f;      /* 永磁磁链 Wb，用于反电动势前馈（0 表示关闭） */
    float delay_comp; /* 反 Park 角度滞后补偿拍数（典型 1.5，0 表示关闭） */
} foc_ctrl_cfg;

typedef struct {
    foc_ctrl_cfg cfg;
    float id_int, iq_int;
    float id, iq;        /* 最近一次测得的 dq 电流，A */
    float vd, vq;        /* 最近一次输出的 dq 电压，V */
    float id_fw;         /* 电压反馈弱磁注入的负 d 轴电流，A (<= 0) */
    float fw_max_a;      /* 最大弱磁深度，A（0 表示关闭弱磁） */
} foc_ctrl;

void foc_ctrl_init(foc_ctrl *c, const foc_ctrl_cfg *cfg);
void foc_ctrl_reset(foc_ctrl *c);
void foc_ctrl_set_fw(foc_ctrl *c, float fw_max_a);
/* 更新电流环增益与补偿参数（不复位积分器）。 */
void foc_ctrl_update_cfg(foc_ctrl *c, float kp, float ki, float v_dt,
                         float ls, float psi_f);

/*
 * 兼容旧接口：等效于 omega_e = 0 的 foc_ctrl_step_ex。
 */
/* 两个 step 函数：-1 为非法输入，0 为正常，1 为 dq 电压限幅。duty 单位为千分比。 */
int foc_ctrl_step(foc_ctrl *c, float ia, float ib, float theta_rad,
                  float id_ref, float iq_ref, float vbus,
                  int32_t dmin, int32_t dmax, int32_t duty[3]);

/*
 * 增强电流环步进：支持电角速度 omega_e (rad/s) 驱动的交叉解耦、反电势前馈、
 * 1.5 拍角度滞后补偿与平滑死区补偿。
 */
int foc_ctrl_step_ex(foc_ctrl *c, float ia, float ib, float theta_rad,
                     float omega_e, float id_ref, float iq_ref, float vbus,
                     int32_t dmin, int32_t dmax, int32_t duty[3]);

#endif
