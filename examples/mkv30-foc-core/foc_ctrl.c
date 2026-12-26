#include "foc_ctrl.h"
#include "foc_math.h"
#include <math.h>

#define SQRT3_2 0.8660254f
#define INV_SQRT3 0.5773503f
/* 死区补偿过零线性过渡带宽（A），消除过零符号抖振 */
#define FOC_DT_SMOOTH_A 0.08f

static inline float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

/* 平滑符号函数：|i| <= FOC_DT_SMOOTH_A 线性过渡，之外饱和到 +/-1。 */
static inline float smooth_sign(float i)
{
    return clampf(i * (1.0f / FOC_DT_SMOOTH_A), -1.0f, 1.0f);
}

void foc_ctrl_init(foc_ctrl *c, const foc_ctrl_cfg *cfg)
{
    c->cfg = *cfg;
    c->fw_max_a = 0.0f;
    foc_ctrl_reset(c);
}

void foc_ctrl_reset(foc_ctrl *c)
{
    c->id_int = c->iq_int = 0.0f;
    c->id = c->iq = 0.0f;
    c->vd = c->vq = 0.0f;
    c->id_fw = 0.0f;
}

void foc_ctrl_set_fw(foc_ctrl *c, float fw_max_a)
{
    c->fw_max_a = clampf(fw_max_a, 0.0f, 4.0f);
    if (c->fw_max_a <= 0.0f) {
        c->id_fw = 0.0f;
    }
}

void foc_ctrl_update_cfg(foc_ctrl *c, float kp, float ki, float v_dt,
                         float ls, float psi_f)
{
    c->cfg.kp = clampf(kp, 0.01f, 20.0f);
    c->cfg.ki = clampf(ki, 0.0f, 20000.0f);
    c->cfg.v_dt = clampf(v_dt, 0.0f, 1.5f);
    c->cfg.ls = clampf(ls, 0.0f, 0.1f);
    c->cfg.psi_f = clampf(psi_f, 0.0f, 0.5f);
}

int foc_ctrl_step(foc_ctrl *c, float ia, float ib, float theta_rad,
                  float id_ref, float iq_ref, float vbus,
                  int32_t dmin, int32_t dmax, int32_t duty[3])
{
    return foc_ctrl_step_ex(c, ia, ib, theta_rad, 0.0f, id_ref, iq_ref,
                            vbus, dmin, dmax, duty);
}

int foc_ctrl_step_ex(foc_ctrl *c, float ia, float ib, float theta_rad,
                     float omega_e, float id_ref, float iq_ref, float vbus,
                     int32_t dmin, int32_t dmax, int32_t duty[3])
{
    /* 本例只返回离线计算结果。错误时不写 duty，调用方必须丢弃该拍。 */
    if (!c || !duty || !isfinite(vbus) || vbus <= 0.0f ||
        !isfinite(theta_rad) || fabsf(theta_rad) > 6.284f ||
        !isfinite(ia) || !isfinite(ib) || !isfinite(omega_e) ||
        !isfinite(id_ref) || !isfinite(iq_ref) ||
        !isfinite(c->cfg.vmax) || c->cfg.vmax <= 0.0f ||
        dmin < 0 || dmax > 1000 || dmin > dmax) {
        return -1;
    }
    float s, co;
    float s_inv, co_inv;
    foc_sin_cos(theta_rad, &s, &co);

    /* Clarke（等幅）与 Park */
    float ialpha = ia;
    float ibeta = (ia + 2.0f * ib) * INV_SQRT3;
    c->id = co * ialpha + s * ibeta;
    c->iq = -s * ialpha + co * ibeta;

    /* 叠加电压反馈弱磁电流（高速电压接近饱和时自动注入负 id，拓宽最高转速） */
    float id_target = id_ref + c->id_fw;
    float ed = id_target - c->id;
    float eq = iq_ref - c->iq;

    /* dq 轴交叉解耦与反电动势前馈（限幅在 ±0.8*vlim 内，保留调节余量） */
    float vlim = c->cfg.vmax;
    float ff_lim = 0.8f * vlim;
    float vd_ff = clampf(-omega_e * c->cfg.ls * c->iq, -ff_lim, ff_lim);
    float vq_ff = clampf(omega_e * (c->cfg.ls * c->id + c->cfg.psi_f), -ff_lim, ff_lim);

    float vd = c->cfg.kp * ed + c->id_int + vd_ff;
    float vq = c->cfg.kp * eq + c->iq_int + vq_ff;

    /* 饱和时限制 d 轴幅值，剩余电压只作为 q 轴上限，不强制用满。 */
    float lim2 = vlim * vlim;
    float mag2 = vd * vd + vq * vq;
    float vd_req = vd, vq_req = vq;
    int sat = 0;
    if (mag2 > lim2) {
        float vd_max = 0.45f * vlim;
        vd = clampf(vd, -vd_max, vd_max);
        float q2 = lim2 - vd * vd;
        float m = (q2 > 0.0f) ? sqrtf(q2) : 0.0f;
        vq = clampf(vq, -m, m);
        sat = 1;
    }
    /* 自动电压反馈弱磁积分器（仅高速 |omega_e| > 800 rad/s 且平滑限速介入） */
    if (c->fw_max_a > 0.0f) {
        if (omega_e > 800.0f || omega_e < -800.0f) {
            float vmag = sat ? vlim : sqrtf(mag2);
            float v_err = clampf((0.95f * vlim) - vmag, -0.25f, 0.50f);
            c->id_fw = clampf(c->id_fw + 12.0f * c->cfg.ts * v_err, -c->fw_max_a, 0.0f);
        } else if (c->id_fw < 0.0f) {
            c->id_fw += 30.0f * c->cfg.ts;
            if (c->id_fw > 0.0f) {
                c->id_fw = 0.0f;
            }
        }
    }
    /* 条件积分：只在误差继续推向饱和方向时停止累加 */
    if (ed * (vd_req - vd) <= 0.0f) {
        c->id_int += c->cfg.ki * c->cfg.ts * ed;
    }
    if (eq * (vq_req - vq) <= 0.0f) {
        c->iq_int += c->cfg.ki * c->cfg.ts * eq;
    }
    c->id_int = clampf(c->id_int, -vlim, vlim);
    c->iq_int = clampf(c->iq_int, -vlim, vlim);
    c->vd = vd;
    c->vq = vq;

    /*
     * 反 Park 角度滞后补偿（拍数由 delay_comp 设置）：三阶小角近似，
     * 省去整次 10 阶三角多项式计算将补偿角限制在 ±0.6 rad。
     */
    if (c->cfg.delay_comp != 0.0f && omega_e != 0.0f) {
        float d = clampf(c->cfg.delay_comp * c->cfg.ts * omega_e, -0.60f, 0.60f);
        float d2 = d * d;
        float cd = 1.0f - (0.5f * d2);
        float sd = d * (1.0f - (0.1666667f * d2));
        co_inv = (co * cd) - (s * sd);
        s_inv = (s * cd) + (co * sd);
    } else {
        s_inv = s;
        co_inv = co;
    }

    /* 反 Park / 反 Clarke */
    float valpha = co_inv * vd - s_inv * vq;
    float vbeta = s_inv * vd + co_inv * vq;
    float va = valpha;
    float vb = -0.5f * valpha + SQRT3_2 * vbeta;
    float vc = -0.5f * valpha - SQRT3_2 * vbeta;

    /* 逐相平滑死区电压补偿：正向电流在死区期间经下管续流拉低相电压，需叠加 +v_dt 补偿 */
    if (c->cfg.v_dt > 0.0f) {
        float ic = -(ia + ib);
        va += c->cfg.v_dt * smooth_sign(ia);
        vb += c->cfg.v_dt * smooth_sign(ib);
        vc += c->cfg.v_dt * smooth_sign(ic);
    }

    /* 最小最大共模注入（等效 SVPWM），使最大与最小指令关于 500‰ 对称 */
    float vmax = va > vb ? (va > vc ? va : vc) : (vb > vc ? vb : vc);
    float vmin = va < vb ? (va < vc ? va : vc) : (vb < vc ? vb : vc);
    float vcm = 0.5f * (vmax + vmin);
    float scale = 1000.0f / vbus; /* V -> ‰ */
    float v0 = va - vcm;
    float v1 = vb - vcm;
    float v2 = vc - vcm;
    duty[0] = (int32_t)(clampf(500.0f + v0 * scale, (float)dmin, (float)dmax) + 0.5f);
    duty[1] = (int32_t)(clampf(500.0f + v1 * scale, (float)dmin, (float)dmax) + 0.5f);
    duty[2] = (int32_t)(clampf(500.0f + v2 * scale, (float)dmin, (float)dmax) + 0.5f);
    return sat;
}
