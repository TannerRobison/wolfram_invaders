#include "wolfram_backend.h"

#include <stdlib.h>
#include <string.h>

static const wolfram_rule_info_t RULES[WOLFRAM_RULE_COUNT] = {
    [WOLFRAM_RULE_30]  = { 30,  "Rule 30",
        "Class 3 chaos: aperiodic, random-looking center column",
        WOLFRAM_INIT_SINGLE },
    [WOLFRAM_RULE_54]  = { 54,  "Rule 54",
        "Class 4: periodic background with gliders that collide and interact",
        WOLFRAM_INIT_RANDOM },
    [WOLFRAM_RULE_90]  = { 90,  "Rule 90",
        "Additive XOR rule: Sierpinski triangle fractal",
        WOLFRAM_INIT_SINGLE },
    [WOLFRAM_RULE_110] = { 110, "Rule 110",
        "Class 4: localized structures on a periodic background; Turing complete",
        WOLFRAM_INIT_RANDOM },
    [WOLFRAM_RULE_184] = { 184, "Rule 184",
        "Traffic flow: cars move right when free, jams drift left",
        WOLFRAM_INIT_RANDOM },
};

const wolfram_rule_info_t *wolfram_rule_info(wolfram_rule_id_t id)
{
    if ((unsigned)id >= WOLFRAM_RULE_COUNT)
        return NULL;
    return &RULES[id];
}

static inline uint8_t cell_at(const uint8_t *row, size_t width, ptrdiff_t i,
                              wolfram_edge_t edge)
{
    if (i < 0)
        return edge == WOLFRAM_EDGE_WRAP ? row[width - 1] : 0;
    if ((size_t)i >= width)
        return edge == WOLFRAM_EDGE_WRAP ? row[0] : 0;
    return row[i];
}

void wolfram_step(uint8_t rule, const uint8_t *cur, uint8_t *next,
                  size_t width, wolfram_edge_t edge)
{
    for (size_t i = 0; i < width; i++) {
        unsigned l = cell_at(cur, width, (ptrdiff_t)i - 1, edge);
        unsigned c = cur[i] & 1u;
        unsigned r = cell_at(cur, width, (ptrdiff_t)i + 1, edge);
        unsigned pattern = (l << 2) | (c << 1) | r;
        next[i] = (rule >> pattern) & 1u;
    }
}

#define DEFINE_RULE(n)                                                          \
    void rule##n(const uint8_t *cur, uint8_t *next, size_t width, wolfram_edge_t edge) \
    {                                                                           \
        wolfram_step(n, cur, next, width, edge);                                \
    }

DEFINE_RULE(0) DEFINE_RULE(1) DEFINE_RULE(2) DEFINE_RULE(3) DEFINE_RULE(4) DEFINE_RULE(5) DEFINE_RULE(6) DEFINE_RULE(7)
DEFINE_RULE(8) DEFINE_RULE(9) DEFINE_RULE(10) DEFINE_RULE(11) DEFINE_RULE(12) DEFINE_RULE(13) DEFINE_RULE(14) DEFINE_RULE(15)
DEFINE_RULE(16) DEFINE_RULE(17) DEFINE_RULE(18) DEFINE_RULE(19) DEFINE_RULE(20) DEFINE_RULE(21) DEFINE_RULE(22) DEFINE_RULE(23)
DEFINE_RULE(24) DEFINE_RULE(25) DEFINE_RULE(26) DEFINE_RULE(27) DEFINE_RULE(28) DEFINE_RULE(29) DEFINE_RULE(30) DEFINE_RULE(31)
DEFINE_RULE(32) DEFINE_RULE(33) DEFINE_RULE(34) DEFINE_RULE(35) DEFINE_RULE(36) DEFINE_RULE(37) DEFINE_RULE(38) DEFINE_RULE(39)
DEFINE_RULE(40) DEFINE_RULE(41) DEFINE_RULE(42) DEFINE_RULE(43) DEFINE_RULE(44) DEFINE_RULE(45) DEFINE_RULE(46) DEFINE_RULE(47)
DEFINE_RULE(48) DEFINE_RULE(49) DEFINE_RULE(50) DEFINE_RULE(51) DEFINE_RULE(52) DEFINE_RULE(53) DEFINE_RULE(54) DEFINE_RULE(55)
DEFINE_RULE(56) DEFINE_RULE(57) DEFINE_RULE(58) DEFINE_RULE(59) DEFINE_RULE(60) DEFINE_RULE(61) DEFINE_RULE(62) DEFINE_RULE(63)
DEFINE_RULE(64) DEFINE_RULE(65) DEFINE_RULE(66) DEFINE_RULE(67) DEFINE_RULE(68) DEFINE_RULE(69) DEFINE_RULE(70) DEFINE_RULE(71)
DEFINE_RULE(72) DEFINE_RULE(73) DEFINE_RULE(74) DEFINE_RULE(75) DEFINE_RULE(76) DEFINE_RULE(77) DEFINE_RULE(78) DEFINE_RULE(79)
DEFINE_RULE(80) DEFINE_RULE(81) DEFINE_RULE(82) DEFINE_RULE(83) DEFINE_RULE(84) DEFINE_RULE(85) DEFINE_RULE(86) DEFINE_RULE(87)
DEFINE_RULE(88) DEFINE_RULE(89) DEFINE_RULE(90) DEFINE_RULE(91) DEFINE_RULE(92) DEFINE_RULE(93) DEFINE_RULE(94) DEFINE_RULE(95)
DEFINE_RULE(96) DEFINE_RULE(97) DEFINE_RULE(98) DEFINE_RULE(99) DEFINE_RULE(100) DEFINE_RULE(101) DEFINE_RULE(102) DEFINE_RULE(103)
DEFINE_RULE(104) DEFINE_RULE(105) DEFINE_RULE(106) DEFINE_RULE(107) DEFINE_RULE(108) DEFINE_RULE(109) DEFINE_RULE(110) DEFINE_RULE(111)
DEFINE_RULE(112) DEFINE_RULE(113) DEFINE_RULE(114) DEFINE_RULE(115) DEFINE_RULE(116) DEFINE_RULE(117) DEFINE_RULE(118) DEFINE_RULE(119)
DEFINE_RULE(120) DEFINE_RULE(121) DEFINE_RULE(122) DEFINE_RULE(123) DEFINE_RULE(124) DEFINE_RULE(125) DEFINE_RULE(126) DEFINE_RULE(127)
DEFINE_RULE(128) DEFINE_RULE(129) DEFINE_RULE(130) DEFINE_RULE(131) DEFINE_RULE(132) DEFINE_RULE(133) DEFINE_RULE(134) DEFINE_RULE(135)
DEFINE_RULE(136) DEFINE_RULE(137) DEFINE_RULE(138) DEFINE_RULE(139) DEFINE_RULE(140) DEFINE_RULE(141) DEFINE_RULE(142) DEFINE_RULE(143)
DEFINE_RULE(144) DEFINE_RULE(145) DEFINE_RULE(146) DEFINE_RULE(147) DEFINE_RULE(148) DEFINE_RULE(149) DEFINE_RULE(150) DEFINE_RULE(151)
DEFINE_RULE(152) DEFINE_RULE(153) DEFINE_RULE(154) DEFINE_RULE(155) DEFINE_RULE(156) DEFINE_RULE(157) DEFINE_RULE(158) DEFINE_RULE(159)
DEFINE_RULE(160) DEFINE_RULE(161) DEFINE_RULE(162) DEFINE_RULE(163) DEFINE_RULE(164) DEFINE_RULE(165) DEFINE_RULE(166) DEFINE_RULE(167)
DEFINE_RULE(168) DEFINE_RULE(169) DEFINE_RULE(170) DEFINE_RULE(171) DEFINE_RULE(172) DEFINE_RULE(173) DEFINE_RULE(174) DEFINE_RULE(175)
DEFINE_RULE(176) DEFINE_RULE(177) DEFINE_RULE(178) DEFINE_RULE(179) DEFINE_RULE(180) DEFINE_RULE(181) DEFINE_RULE(182) DEFINE_RULE(183)
DEFINE_RULE(184) DEFINE_RULE(185) DEFINE_RULE(186) DEFINE_RULE(187) DEFINE_RULE(188) DEFINE_RULE(189) DEFINE_RULE(190) DEFINE_RULE(191)
DEFINE_RULE(192) DEFINE_RULE(193) DEFINE_RULE(194) DEFINE_RULE(195) DEFINE_RULE(196) DEFINE_RULE(197) DEFINE_RULE(198) DEFINE_RULE(199)
DEFINE_RULE(200) DEFINE_RULE(201) DEFINE_RULE(202) DEFINE_RULE(203) DEFINE_RULE(204) DEFINE_RULE(205) DEFINE_RULE(206) DEFINE_RULE(207)
DEFINE_RULE(208) DEFINE_RULE(209) DEFINE_RULE(210) DEFINE_RULE(211) DEFINE_RULE(212) DEFINE_RULE(213) DEFINE_RULE(214) DEFINE_RULE(215)
DEFINE_RULE(216) DEFINE_RULE(217) DEFINE_RULE(218) DEFINE_RULE(219) DEFINE_RULE(220) DEFINE_RULE(221) DEFINE_RULE(222) DEFINE_RULE(223)
DEFINE_RULE(224) DEFINE_RULE(225) DEFINE_RULE(226) DEFINE_RULE(227) DEFINE_RULE(228) DEFINE_RULE(229) DEFINE_RULE(230) DEFINE_RULE(231)
DEFINE_RULE(232) DEFINE_RULE(233) DEFINE_RULE(234) DEFINE_RULE(235) DEFINE_RULE(236) DEFINE_RULE(237) DEFINE_RULE(238) DEFINE_RULE(239)
DEFINE_RULE(240) DEFINE_RULE(241) DEFINE_RULE(242) DEFINE_RULE(243) DEFINE_RULE(244) DEFINE_RULE(245) DEFINE_RULE(246) DEFINE_RULE(247)
DEFINE_RULE(248) DEFINE_RULE(249) DEFINE_RULE(250) DEFINE_RULE(251) DEFINE_RULE(252) DEFINE_RULE(253) DEFINE_RULE(254) DEFINE_RULE(255)

#undef DEFINE_RULE

/* xorshift32: small, deterministic, no dependency on rand() state. */
static uint32_t xorshift32(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

void wolfram_init_row(uint8_t *row, size_t width, wolfram_init_t init, uint32_t seed)
{
    if (width == 0)
        return;

    if (init == WOLFRAM_INIT_SINGLE) {
        memset(row, 0, width);
        row[width / 2] = 1;
        return;
    }

    uint32_t state = seed ? seed : 0x9E3779B9u; /* xorshift must not start at 0 */
    for (size_t i = 0; i < width; i++)
        row[i] = (xorshift32(&state) >> 31) & 1u;
}

void wolfram_evolve(uint8_t rule, uint8_t *grid, size_t width,
                    size_t generations, wolfram_edge_t edge)
{
    for (size_t g = 1; g < generations; g++)
        wolfram_step(rule, grid + (g - 1) * width, grid + g * width, width, edge);
}

uint8_t *wolfram_generate(wolfram_rule_id_t id, size_t width, size_t generations,
                          wolfram_edge_t edge, uint32_t seed)
{
    const wolfram_rule_info_t *info = wolfram_rule_info(id);
    if (!info || width == 0 || generations == 0 || width > SIZE_MAX / generations)
        return NULL;

    uint8_t *grid = malloc(width * generations);
    if (!grid)
        return NULL;

    wolfram_init_row(grid, width, info->suggested_init, seed);
    wolfram_evolve(info->number, grid, width, generations, edge);
    return grid;
}
