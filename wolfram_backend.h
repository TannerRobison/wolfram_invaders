#ifndef WOLFRAM_BACKEND_H
#define WOLFRAM_BACKEND_H

#include <stddef.h>
#include <stdint.h>

/*
 * Elementary (1D, 2-state, radius-1) Wolfram cellular automata.
 *
 * Cells are stored one per byte (0 = dead, 1 = alive). A "grid" is
 * `generations` rows of `width` cells laid out row-major, row 0 being
 * the initial state.
 */

typedef enum {
    WOLFRAM_EDGE_WRAP,  /* toroidal: left of cell 0 is cell width-1 */
    WOLFRAM_EDGE_ZERO   /* cells outside the row are always dead */
} wolfram_edge_t;

typedef enum {
    WOLFRAM_INIT_SINGLE, /* one live cell in the center */
    WOLFRAM_INIT_RANDOM  /* each cell alive with probability ~1/2 */
} wolfram_init_t;

/* The five automata provided by this module. */
typedef enum {
    WOLFRAM_RULE_30,   /* chaotic; used as a PRNG in Mathematica */
    WOLFRAM_RULE_54,   /* complex; regular background with interacting particles */
    WOLFRAM_RULE_90,   /* additive; Sierpinski triangle from a single cell */
    WOLFRAM_RULE_110,  /* complex; proven Turing complete */
    WOLFRAM_RULE_184,  /* traffic flow / particle conservation */
    WOLFRAM_RULE_COUNT
} wolfram_rule_id_t;

typedef struct {
    uint8_t number;           /* Wolfram code, 0-255 */
    const char *name;         /* e.g. "Rule 30" */
    const char *description;  /* one-line summary for display */
    wolfram_init_t suggested_init; /* initial state that best shows it off */
} wolfram_rule_info_t;

/* Metadata for one of the five rules; NULL if id is out of range. */
const wolfram_rule_info_t *wolfram_rule_info(wolfram_rule_id_t id);

/* Generic step for any of the 256 elementary rules: cur -> next.
 * `cur` and `next` must not overlap. */
void wolfram_step(uint8_t rule, const uint8_t *cur, uint8_t *next,
                  size_t width, wolfram_edge_t edge);

/* One step function per elementary rule, rule0() through rule255().
 * Each is equivalent to wolfram_step(N, cur, next, width, edge). */
void rule0(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule1(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule2(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule3(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule4(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule5(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule6(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule7(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule8(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule9(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule10(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule11(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule12(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule13(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule14(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule15(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule16(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule17(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule18(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule19(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule20(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule21(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule22(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule23(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule24(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule25(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule26(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule27(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule28(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule29(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule30(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule31(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule32(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule33(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule34(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule35(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule36(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule37(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule38(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule39(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule40(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule41(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule42(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule43(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule44(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule45(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule46(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule47(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule48(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule49(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule50(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule51(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule52(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule53(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule54(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule55(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule56(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule57(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule58(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule59(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule60(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule61(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule62(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule63(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule64(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule65(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule66(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule67(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule68(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule69(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule70(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule71(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule72(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule73(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule74(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule75(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule76(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule77(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule78(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule79(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule80(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule81(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule82(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule83(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule84(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule85(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule86(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule87(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule88(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule89(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule90(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule91(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule92(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule93(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule94(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule95(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule96(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule97(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule98(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule99(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule100(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule101(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule102(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule103(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule104(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule105(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule106(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule107(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule108(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule109(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule110(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule111(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule112(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule113(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule114(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule115(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule116(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule117(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule118(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule119(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule120(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule121(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule122(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule123(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule124(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule125(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule126(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule127(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule128(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule129(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule130(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule131(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule132(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule133(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule134(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule135(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule136(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule137(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule138(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule139(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule140(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule141(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule142(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule143(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule144(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule145(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule146(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule147(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule148(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule149(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule150(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule151(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule152(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule153(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule154(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule155(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule156(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule157(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule158(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule159(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule160(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule161(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule162(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule163(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule164(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule165(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule166(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule167(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule168(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule169(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule170(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule171(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule172(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule173(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule174(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule175(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule176(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule177(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule178(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule179(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule180(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule181(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule182(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule183(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule184(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule185(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule186(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule187(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule188(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule189(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule190(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule191(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule192(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule193(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule194(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule195(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule196(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule197(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule198(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule199(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule200(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule201(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule202(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule203(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule204(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule205(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule206(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule207(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule208(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule209(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule210(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule211(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule212(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule213(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule214(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule215(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule216(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule217(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule218(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule219(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule220(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule221(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule222(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule223(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule224(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule225(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule226(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule227(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule228(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule229(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule230(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule231(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule232(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule233(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule234(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule235(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule236(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule237(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule238(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule239(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule240(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule241(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule242(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule243(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule244(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule245(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule246(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule247(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule248(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule249(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule250(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule251(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule252(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule253(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule254(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);
void rule255(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge);

/* Fill a row with an initial state. `seed` is only used for WOLFRAM_INIT_RANDOM. */
void wolfram_init_row(uint8_t *row, size_t width, wolfram_init_t init, uint32_t seed);

/* Evolve row 0 of `grid` through rows 1..generations-1 using `rule`. */
void wolfram_evolve(uint8_t rule, uint8_t *grid, size_t width,
                    size_t generations, wolfram_edge_t edge);

/* Convenience: allocate, initialize with the rule's suggested init, and
 * evolve a full grid. Caller frees with free(). Returns NULL on bad
 * arguments or allocation failure. */
uint8_t *wolfram_generate(wolfram_rule_id_t id, size_t width, size_t generations,
                          wolfram_edge_t edge, uint32_t seed);

#endif /* WOLFRAM_BACKEND_H */
