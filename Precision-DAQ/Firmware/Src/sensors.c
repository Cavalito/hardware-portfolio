#include "sensors.h"

#include <math.h>
#include <stddef.h>

/* Coeficientes de Callendar-Van Dusen da IEC 60751. */
#define CVD_A 3.9083e-3
#define CVD_B (-5.775e-7)
#define CVD_C (-4.183e-12)

/* 28 bisseções reduzem 1600 °C a menos de 0,00001 °C. */
#define BISECTIONS 28U

/* Funções de referência do ITS-90, da base de dados SRD 60 do NIST:
   mV em função de °C, do termo constante para o de maior ordem. */
static const double k_neg[] = {
    0.0, 0.394501280250E-01, 0.236223735980E-04, -0.328589067840E-06, -0.499048287770E-08,
    -0.675090591730E-10, -0.574103274280E-12, -0.310888728940E-14, -0.104516093650E-16,
    -0.198892668780E-19, -0.163226974860E-22};
static const double k_pos[] = {
    -0.176004136860E-01, 0.389212049750E-01, 0.185587700320E-04, -0.994575928740E-07,
    0.318409457190E-09, -0.560728448890E-12, 0.560750590590E-15, -0.320207200030E-18,
    0.971511471520E-22, -0.121047212750E-25};
static const double j_low[] = {
    0.0, 0.503811878150E-01, 0.304758369300E-04, -0.856810657200E-07, 0.132281952950E-09,
    -0.170529583370E-12, 0.209480906970E-15, -0.125383953360E-18, 0.156317256970E-22};
static const double j_high[] = {
    0.296456256810E+03, -0.149761277860E+01, 0.317871039240E-02, -0.318476867010E-05,
    0.157208190040E-08, -0.306913690560E-12};
static const double t_neg[] = {
    0.0, 0.387481063640E-01, 0.441944343470E-04, 0.118443231050E-06, 0.200329735540E-07,
    0.901380195590E-09, 0.226511565930E-10, 0.360711542050E-12, 0.384939398830E-14,
    0.282135219250E-16, 0.142515947790E-18, 0.487686622860E-21, 0.107955392700E-23,
    0.139450270620E-26, 0.797951539270E-30};
static const double t_pos[] = {
    0.0, 0.387481063640E-01, 0.332922278800E-04, 0.206182434040E-06, -0.218822568460E-08,
    0.109968809280E-10, -0.308157587720E-13, 0.454791352900E-16, -0.275129016730E-19};
static const double n_neg[] = {
    0.0, 0.261591059620E-01, 0.109574842280E-04, -0.938411115540E-07, -0.464120397590E-10,
    -0.263033577160E-11, -0.226534380030E-13, -0.760893007910E-16, -0.934196678350E-19};
static const double n_pos[] = {
    0.0, 0.259293946010E-01, 0.157101418800E-04, 0.438256272370E-07, -0.252611697940E-09,
    0.643118193390E-12, -0.100634715190E-14, 0.997453389920E-18, -0.608632456070E-21,
    0.208492293390E-24, -0.306821961510E-28};

#define TERMS(c) c, sizeof(c) / sizeof((c)[0])

typedef struct {
    double min_c, split_c, max_c;
    const double *low;
    size_t low_terms;
    const double *high;
    size_t high_terms;
} tc_table_t;

static const tc_table_t tables[TC_TYPES] = {
    [TC_K] = {-200.0, 0.0, 1372.0, TERMS(k_neg), TERMS(k_pos)},
    [TC_J] = {-200.0, 760.0, 1200.0, TERMS(j_low), TERMS(j_high)},
    [TC_T] = {-200.0, 0.0, 400.0, TERMS(t_neg), TERMS(t_pos)},
    [TC_N] = {-200.0, 0.0, 1300.0, TERMS(n_neg), TERMS(n_pos)},
};

static double polynomial(const double *c, size_t terms, double x)
{
    double y = 0.0;
    while (terms > 0U) {
        terms--;
        y = y * x + c[terms];
    }
    return y;
}

double rtd_ratio(double celsius)
{
    double ratio = 1.0 + celsius * (CVD_A + celsius * CVD_B);
    if (celsius < 0.0) {
        ratio += CVD_C * (celsius - 100.0) * celsius * celsius * celsius;
    }
    return ratio;
}

double tc_millivolts(tc_type_t type, double celsius)
{
    const tc_table_t *t = &tables[type];
    if (celsius <= t->split_c) {
        return polynomial(t->low, t->low_terms, celsius);
    }
    double mv = polynomial(t->high, t->high_terms, celsius);
    if (type == TC_K) {
        const double d = celsius - 0.126968600000E+03;
        mv += 0.118597600000E+00 * exp(-0.118343200000E-03 * d * d);
    }
    return mv;
}

double tc_min_c(tc_type_t type)
{
    return tables[type].min_c;
}

double tc_max_c(tc_type_t type)
{
    return tables[type].max_c;
}

/* type TC_OFF: curva do RTD. As duas curvas só crescem dentro das faixas usadas. */
static double curve(tc_type_t type, double celsius)
{
    return (type == TC_OFF) ? rtd_ratio(celsius) : tc_millivolts(type, celsius);
}

static bool invert(tc_type_t type, double low, double high, double y, double *celsius)
{
    /* Escrito assim para que NaN também seja recusado. */
    if (!((y >= curve(type, low)) && (y <= curve(type, high)))) {
        return false;
    }
    for (uint32_t i = 0U; i < BISECTIONS; i++) {
        const double middle = 0.5 * (low + high);
        if (curve(type, middle) < y) {
            low = middle;
        } else {
            high = middle;
        }
    }
    *celsius = 0.5 * (low + high);
    return true;
}

bool rtd_celsius(double ratio, double *celsius)
{
    return invert(TC_OFF, RTD_MIN_C, RTD_MAX_C, ratio, celsius);
}

bool tc_celsius(tc_type_t type, double millivolts, double *celsius)
{
    return invert(type, tables[type].min_c, tables[type].max_c, millivolts, celsius);
}
