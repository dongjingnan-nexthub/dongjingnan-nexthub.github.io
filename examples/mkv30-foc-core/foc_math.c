#include "foc_math.h"

#include <stdint.h>

#define FOC_TWO_OVER_PI 0.63661977236758134308f
#define FOC_PI_OVER_2   1.57079632679489661923f

/* sin(r) = r + r^3*c3 + r^5*c5 + r^7*c7 + r^9*c9，|r| <= pi/4。 */
#define FOC_SIN_C3 (-1.6666666666666666e-1f)
#define FOC_SIN_C5 ( 8.3333333333333333e-3f)
#define FOC_SIN_C7 (-1.9841269841269841e-4f)
#define FOC_SIN_C9 ( 2.7557319223985891e-6f)

/* cos(r) = 1 + r^2*c2 + r^4*c4 + ... + r^10*c10，|r| <= pi/4。 */
#define FOC_COS_C2 (-5.0e-1f)
#define FOC_COS_C4 ( 4.1666666666666667e-2f)
#define FOC_COS_C6 (-1.3888888888888889e-3f)
#define FOC_COS_C8 ( 2.4801587301587302e-5f)
#define FOC_COS_C10 (-2.7557319223985891e-7f)

void foc_sin_cos(float rad, float *s, float *c)
{
    float scaled = rad * FOC_TWO_OVER_PI;
    float remainder;
    float r2;
    float sin_r;
    float cos_r;
    int32_t quadrant_q;
    int32_t quadrant;

    /* 四舍五入到最近的 pi/2 倍数；显式转换避免隐式 float->int。 */
    if (scaled >= 0.0f) {
        quadrant_q = (int32_t)(scaled + 0.5f);
    } else {
        quadrant_q = (int32_t)(scaled - 0.5f);
    }

    remainder = rad - (float)quadrant_q * FOC_PI_OVER_2;
    r2 = remainder * remainder;

    sin_r = remainder * (1.0f + r2 * (FOC_SIN_C3 +
                  r2 * (FOC_SIN_C5 +
                  r2 * (FOC_SIN_C7 +
                  r2 * FOC_SIN_C9))));

    cos_r = 1.0f + r2 * (FOC_COS_C2 +
                  r2 * (FOC_COS_C4 +
                  r2 * (FOC_COS_C6 +
                  r2 * (FOC_COS_C8 +
                  r2 * FOC_COS_C10))));

    quadrant = quadrant_q & 3;
    switch (quadrant) {
    case 0:
        *s = sin_r;
        *c = cos_r;
        break;
    case 1:
        *s = cos_r;
        *c = -sin_r;
        break;
    case 2:
        *s = -sin_r;
        *c = -cos_r;
        break;
    default:
        *s = -cos_r;
        *c = sin_r;
        break;
    }
}
