/* ee_float.h - the EE FPU (COP1) and VU0 macro arithmetic as the port's measured model states it
 * (tools/ee_float_model.py, docs/EE_FLOAT_MODEL.md: fitted to and checked against results recorded
 * by single-stepping instruction instances of the original boot ELF). All values are raw binary32
 * bit patterns. Proved against the Python model by tools/assetbuild/check_eefloat.py. */
#ifndef EE_FLOAT_H
#define EE_FLOAT_H
#include <stdint.h>

uint32_t eef_add(uint32_t a, uint32_t b);           /* ADD.S / ADDA.S */
uint32_t eef_sub(uint32_t a, uint32_t b);           /* SUB.S / SUBA.S */
uint32_t eef_mul(uint32_t a, uint32_t b);           /* MUL.S / MULA.S */
uint32_t eef_div(uint32_t a, uint32_t b);           /* DIV.S */
uint32_t eef_madd(uint32_t acc, uint32_t a, uint32_t b);
uint32_t eef_msub(uint32_t acc, uint32_t a, uint32_t b);
uint32_t eef_neg(uint32_t a);
uint32_t eef_cvt_w_s(uint32_t a);
uint32_t eef_cvt_s_w(uint32_t i);
int eef_c_eq(uint32_t a, uint32_t b);
int eef_c_lt(uint32_t a, uint32_t b);
int eef_c_le(uint32_t a, uint32_t b);

/* VU0 macro lanes, by form (ee_float_model.VU_FORMS) */
enum { VU_ADD, VU_ADDBC, VU_ADDQ, VU_SUB, VU_SUBBC, VU_MUL, VU_MULBC, VU_MULQ, VU_MULABC, VU_MADDBC,
       VU_MADDABC, VU_OPMULA, VU_OPMSUB, VU_NOPS };
extern const char *const vu_op_names[VU_NOPS];
/* returns 0 and the lane in *out, or -1 when the form never occurs in the original (unmeasured) */
int vu_lane(int op, int dest, int bc, uint32_t s, uint32_t t, uint32_t acc, uint32_t *out);
int vu_div(uint32_t a, uint32_t b, int fsf, int ftf, uint32_t *out);
uint32_t vu_sqrt(uint32_t b);

#endif
