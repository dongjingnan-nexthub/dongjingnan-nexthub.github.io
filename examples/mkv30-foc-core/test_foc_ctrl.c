#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "foc_ctrl.h"

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

/* 固定电角度的 RL 模型，占空比延迟一拍 */
int main(void)
{
    const float ts = 1e-4f, R = 0.2f, L = 0.0005f, vbus = 16.0f;
    foc_ctrl_cfg cfg = { 0.5f, 400.0f, 6.0f, ts, 0, 0, 0, 0 };
    foc_ctrl c;
    foc_ctrl_init(&c, &cfg);

    float ia = 0, ib = 0, th = 0.7f;
    int32_t duty[3] = {500, 500, 500}, pend[3] = {500, 500, 500};
    float peak = 0, id_ref = 0;
    for (int n = 0; n < 20000; n++) {
        id_ref = n < 5000 ? 0.5f * (float)n / 5000.0f : 0.5f; /* 斜坡给定 */
        int32_t d[3];
        foc_ctrl_step(&c, ia, ib, th, id_ref, 0.0f, vbus, 300, 700, d);
        /* 上一拍计算的占空比此刻生效 */
        for (int i = 0; i < 3; i++) { duty[i] = pend[i]; pend[i] = d[i]; }
        float va = ((float)(duty[0] - 500)) * vbus / 1000.0f;
        float vb = ((float)(duty[1] - 500)) * vbus / 1000.0f;
        float vc = ((float)(duty[2] - 500)) * vbus / 1000.0f;
        float vm = (va + vb + vc) / 3.0f;
        va -= vm; vb -= vm;
        ia += ts * (va - R * ia) / L;
        ib += ts * (vb - R * ib) / L;
        if (fabsf(ia) > peak) peak = fabsf(ia);
    }
    printf("id=%.3f iq=%.3f peak_a=%.3f\n", c.id, c.iq, peak);
    CHECK(fabsf(c.id - 0.5f) < 0.02f);
    CHECK(fabsf(c.iq) < 0.02f);
    CHECK(peak < 0.62f); /* 缓升无过冲尖峰 */
    printf("test_foc_ctrl OK\n");
    return 0;
}
