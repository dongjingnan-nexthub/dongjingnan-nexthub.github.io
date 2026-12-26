/* PC-only regression tests. No target access. */
#include "foc_ctrl.h"
#include "foc_math.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void)
{
    foc_ctrl_cfg cfg = {0.5f, 400.0f, 3.0f, 0.0001f, 0, 0, 0, 0};
    foc_ctrl c;
    int32_t duty[3] = {-1, -1, -1};
    foc_ctrl_init(&c, &cfg);
    assert(foc_ctrl_step(&c, 0, 0, 0, 0, 0, 0, 280, 720, duty) == -1);
    assert(duty[0] == -1 && duty[1] == -1 && duty[2] == -1);
    assert(foc_ctrl_step(&c, 0, 0, 0, 0, 0, 16, 280, 720, duty) == 0);
    assert(duty[0] == 500 && duty[1] == 500 && duty[2] == 500);
    for (int sign = -1; sign <= 1; sign += 2) {
        foc_ctrl_reset(&c);
        assert(foc_ctrl_step(&c, 0, 0, 0, sign * 20, 0, 16, 280, 720, duty) == 1);
        assert(c.vq == 0 && c.id_int == 0);
        assert(foc_ctrl_step(&c, 0, 0, 0, sign * 20, -sign, 16, 280, 720, duty) == 1);
        assert(fabsf(c.vq + 0.5f * sign) < 1e-6f);
    }
    cfg.v_dt = 0.06f;
    cfg.ls = 0.0002f;
    cfg.psi_f = 0.0014f;
    cfg.delay_comp = 1.5f;
    foc_ctrl_init(&c, &cfg);
    foc_ctrl_set_fw(&c, 0.8f);
    for (int n = 0; n < 4096; n++) {
        float angle = (float)n * 6.2831853f / 4096.0f;
        float s, co;
        foc_sin_cos(angle, &s, &co);
        assert(fabsf(s - sinf(angle)) < 1e-5f);
        assert(fabsf(co - cosf(angle)) < 1e-5f);
        int rc = foc_ctrl_step_ex(&c, s, co, angle, 2000*s, 0, 10*co, 12, 280, 720, duty);
        assert(rc == 0 || rc == 1);
        assert(hypotf(c.vd, c.vq) <= cfg.vmax + 0.0001f);
        assert(c.id_fw >= -0.8f && c.id_fw <= 0.0f);
        for (int k = 0; k < 3; k++) assert(duty[k] >= 280 && duty[k] <= 720);
    }
    puts("test_limits OK");
    return 0;
}
