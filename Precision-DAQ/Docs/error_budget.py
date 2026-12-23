"""Orçamento de erro das entradas. Usa só limites máximos de datasheet, salvo onde está escrito "estimado".
Uso: python error_budget.py   (sem dependências). As tabelas de calculations.md saem daqui."""
import math
import sys

DT = 25.0            # variação de temperatura ambiente em torno de 25 °C (faixa de 0 a 50 °C)
IDAC = 250e-6
RREF, RREF_TOL, RREF_TC = 4020.0, 500e-6, 10e-6
VREF, VREF_TOL, VREF_TC = 2.5, 500e-6, 8e-6
G_TOL, G_TC, G_TC_BYP = 120e-6, 4e-6, 1e-6
OFS, OFS_TC = 2e-6, 10e-9          # com global chop
INL, INL_BYP = 15e-6, 10e-6        # fração do fundo de escala total (2 x VREF / ganho)
I_DIF, I_DIF_TC = 1e-9, 1e-12      # corrente diferencial de entrada com PGA
R_SER = 2 * 3000.0                 # duas proteções de 3 kohm em série com o par
I_REF = 15e-9                      # corrente de REFP0 com buffer
I_LEAK = 50e-9                     # fuga máxima do supressor (especificada a 36 V; aqui há 1 V)

A, B, C = 3.9083e-3, -5.775e-7, -4.183e-12


def r_pt(t, r0):
    return r0 * (1 + A * t + B * t * t + (C * (t - 100) * t ** 3 if t < 0 else 0))


def s_pt(t, r0):
    return (r_pt(t + .01, r0) - r_pt(t - .01, r0)) / .02


def resumo(titulo, itens, sens, unid, ruido):
    """itens: (nome, inicial, deriva, sai_com_calibracao). Valores na grandeza medida; sens converte para a unidade final."""
    print('\n### ' + titulo + '\n')
    print('| Parcela | A 25 °C | De 0 a 50 °C (acréscimo) | Sai na calibração |\n|---|---|---|---|')
    f = lambda v: ('%.4f' % (v / sens)).replace('.', ',')
    for n, a, d, c in itens:
        print('| %s | %s | %s | %s |' % (n, f(a), f(d), 'sim' if c else 'não'))
    casos = (('Sem calibração, 25 °C', [i[1] for i in itens]),
             ('Sem calibração, 0 a 50 °C', [i[1] for i in itens] + [i[2] for i in itens]),
             ('Calibrada, 25 °C', [i[1] for i in itens if not i[3]]),
             ('Calibrada, 0 a 50 °C', [i[1] for i in itens if not i[3]] + [i[2] for i in itens]))
    print('\n| Resultado (%s) | Soma dos máximos | Soma quadrática |\n|---|---|---|' % unid)
    out = {}
    for n, v in casos:
        s, q = sum(v) / sens, math.sqrt(sum(x * x for x in v)) / sens
        out[n] = (s, q)
        print('| %s | ±%s | ±%s |' % (n, ('%.3f' % s).replace('.', ','), ('%.3f' % q).replace('.', ',')))
    print('\nRuído: %s %s de pico a pico (6,6 vezes o valor eficaz).' % (('%.4f' % (6.6 * ruido / sens)).replace('.', ','), unid))
    return out


def rtd(nome, r0, ganho, t, ruido_v):
    r = r_pt(t, r0)
    return resumo('%s a %d °C (%s Ω, ganho %d)' % (nome, t, ('%.2f' % r).replace('.', ','), ganho), [
        ('R15, referência de 4,02 kΩ (0,05 %, 10 ppm/°C)', r * RREF_TOL, r * RREF_TC * DT, True),
        ('Ganho do conversor (120 ppm, 4 ppm/°C)', r * G_TOL, r * G_TC * DT, True),
        ('Não linearidade (15 ppm)', INL * 2 * RREF / ganho, 0, False),
        ('Offset com chop (2 µV, 10 nV/°C)', OFS / IDAC, OFS_TC * DT / IDAC, True),
        ('Corrente de entrada em 2 × 3 kΩ (1 nA)', I_DIF * R_SER / IDAC, I_DIF_TC * DT * R_SER / IDAC, True),
        ('Corrente de REFP0 em R16 (15 nA)', r * I_REF * 3000 / (IDAC * RREF), 0, True),
        ('Fuga de D10 no nó F− (50 nA)', r * I_LEAK / IDAC, 0, True),
    ], s_pt(t, r0), '°C', ruido_v / IDAC)


def termopar(t, v, sens, cj_med):
    fs = 2 * VREF / 32
    return resumo('Termopar K a %d °C (%s mV, %s µV/°C, ganho 32)' % (t, ('%.3f' % (v * 1e3)).replace('.', ','), ('%.1f' % (sens * 1e6)).replace('.', ',')), [
        ('Referência de 2,5 V (0,05 %, 8 ppm/°C)', v * VREF_TOL, v * VREF_TC * DT, True),
        ('Ganho do conversor (120 ppm, 4 ppm/°C)', v * G_TOL, v * G_TC * DT, True),
        ('Não linearidade (15 ppm)', INL * fs, 0, False),
        ('Offset com chop (2 µV, 10 nV/°C)', OFS, OFS_TC * DT, True),
        ('Corrente de entrada em 2 × 3 kΩ (1 nA)', I_DIF * R_SER, I_DIF_TC * DT * R_SER, True),
        ('RT1, sensor da junta fria (F0,3)', (.3 + .005 * 25) * sens, .005 * DT * sens, True),
        ('Medição de RT1', cj_med * sens, cj_med * sens * .3, True),
        ('Diferença entre RT1 e o borne (estimada em 0,5 °C)', .5 * sens, 0, False),
    ], sens, '°C', .070e-6)


def laco(i):
    v = i * 49.9
    return resumo('4-20 mA com %d mA' % round(i * 1e3), [
        ('Shunt de 49,9 Ω (0,1 %, 10 ppm/°C)', v * 1e-3, v * 10e-6 * DT, True),
        ('Referência de 2,5 V (0,05 %, 8 ppm/°C)', v * VREF_TOL, v * VREF_TC * DT, True),
        ('Ganho do conversor (120 ppm, 1 ppm/°C)', v * G_TOL, v * G_TC_BYP * DT, True),
        ('Não linearidade (10 ppm)', INL_BYP * 2 * VREF, 0, False),
        ('Offset com chop (2 µV, 10 nV/°C)', OFS, OFS_TC * DT, True),
        ('Corrente de entrada em 3 kΩ (0,5 nA + 1 nA/V)', (0.5e-9 + 1e-9 * v) * 3000, 5e-12 * DT * 3000, True),
        ('Fuga de D12 (50 nA)', I_LEAK * 49.9, 0, True),
    ], 49.9 * 1e-6, 'µA', .90e-6)


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    rtd('PT100', 100.0, 8, 100, .14e-6)
    rtd('PT100', 100.0, 8, 600, .14e-6)
    k = rtd('PT1000', 1000.0, 1, 100, .90e-6)
    cj = rtd('PT1000 da junta fria', 1000.0, 1, 25, .90e-6)
    termopar(500, 20.644e-3, 42.6e-6, cj['Sem calibração, 25 °C'][0])
    laco(.004)
    laco(.020)
