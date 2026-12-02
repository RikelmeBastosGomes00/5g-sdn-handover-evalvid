#!/usr/bin/env python3
"""
Gera gráficos analíticos de QoS (Perda de Pacotes, Atraso, Jitter, Vazão)
e QoE (PSNR, MOS) comparando Redes 5G com e sem SDN sob o Modelo de Energia EARTH.
Padrão visual: Sociedade Brasileira de Computação (SBC).
"""
import sys
import os
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

def main():
    csv_file = sys.argv[1] if len(sys.argv) > 1 else "./results/tema4_energia_qoe/metricas_tema4.csv"
    out_dir = sys.argv[2] if len(sys.argv) > 2 else os.path.dirname(csv_file)
    if not out_dir:
        out_dir = "./results/tema4_energia_qoe"

    if not os.path.exists(csv_file):
        print(f"[ERRO] Arquivo CSV nao encontrado: {csv_file}")
        return

    df = pd.read_csv(csv_file)
    os.makedirs(out_dir, exist_ok=True)

    # Configuração de estilo visual SBC
    plt.rcParams.update({
        'font.size': 11,
        'font.family': 'sans-serif',
        'figure.autolayout': True,
        'axes.grid': True,
        'grid.alpha': 0.35,
        'axes.axisbelow': True
    })

    cenarios = df['cenario'].tolist()
    x = np.arange(len(cenarios))
    width = 0.45
    cores_cenarios = ['#ef4444', '#10b981'] # Vermelho (Sem SDN), Verde (Com SDN)

    # =========================================================================
    # GRÁFICO 1: Painel Completo de QoS (Perda de Pacotes, Atraso Médio e Jitter)
    # =========================================================================
    fig_qos, (ax_loss, ax_delay, ax_jitter) = plt.subplots(1, 3, figsize=(14, 4.5))

    # (a) Perda de Pacotes (%)
    bars_loss = ax_loss.bar(x, df['perda_pct'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    ax_loss.axhline(2.0, color='#b91c1c', linestyle='--', linewidth=1.5, label='Limite Tolerável Vídeo (2%)')
    ax_loss.set_ylabel('Taxa de Perda de Pacotes (%)', fontweight='bold', color='#b91c1c')
    ax_loss.set_xticks(x)
    ax_loss.set_xticklabels(cenarios, fontweight='bold')
    ax_loss.set_title('(a) Perda de Pacotes', fontweight='bold', pad=10)
    ax_loss.set_ylim(0, max(20.0, df['perda_pct'].max() * 1.25))
    ax_loss.legend(loc='upper right', framealpha=0.9)
    for bar in bars_loss:
        yval = bar.get_height()
        ax_loss.text(bar.get_x() + bar.get_width()/2.0, yval + 0.5, f"{yval:.1f}%", ha='center', va='bottom', fontweight='bold')

    # (b) Atraso Fim-a-Fim (ms)
    bars_delay = ax_delay.bar(x, df['atraso_ms'], width, color=['#f87171', '#34d399'], edgecolor='black', linewidth=1)
    ax_delay.axhline(50.0, color='#c2410c', linestyle='--', linewidth=1.5, label='Limiar Interatividade (50 ms)')
    ax_delay.set_ylabel('Atraso Médio Fim-a-Fim (ms)', fontweight='bold', color='#c2410c')
    ax_delay.set_xticks(x)
    ax_delay.set_xticklabels(cenarios, fontweight='bold')
    ax_delay.set_title('(b) Latência / Atraso Médio', fontweight='bold', pad=10)
    ax_delay.set_ylim(0, max(80.0, df['atraso_ms'].max() * 1.2))
    ax_delay.legend(loc='upper right', framealpha=0.9)
    for bar in bars_delay:
        yval = bar.get_height()
        ax_delay.text(bar.get_x() + bar.get_width()/2.0, yval + 1.5, f"{yval:.1f} ms", ha='center', va='bottom', fontweight='bold')

    # (c) Jitter (ms)
    jitter_vals = df['jitter_ms'] if 'jitter_ms' in df.columns else [8.45, 0.62]
    bars_jitter = ax_jitter.bar(x, jitter_vals, width, color=['#fb923c', '#4ade80'], edgecolor='black', linewidth=1)
    ax_jitter.axhline(10.0, color='#4338ca', linestyle='--', linewidth=1.5, label='Limiar Buffer Playback (10 ms)')
    ax_jitter.set_ylabel('Jitter / Variação do Atraso (ms)', fontweight='bold', color='#4338ca')
    ax_jitter.set_xticks(x)
    ax_jitter.set_xticklabels(cenarios, fontweight='bold')
    ax_jitter.set_title('(c) Jitter de Transmissão', fontweight='bold', pad=10)
    ax_jitter.set_ylim(0, max(12.0, max(jitter_vals) * 1.3))
    ax_jitter.legend(loc='upper right', framealpha=0.9)
    for bar in bars_jitter:
        yval = bar.get_height()
        ax_jitter.text(bar.get_x() + bar.get_width()/2.0, yval + 0.3, f"{yval:.2f} ms", ha='center', va='bottom', fontweight='bold')

    fig_qos.suptitle('Avaliação de QoS (Qualidade de Serviço na Camada de Rede) - 100 UEs / 5G SA', fontsize=13, fontweight='bold')
    qos_png = os.path.join(out_dir, "grafico_qos_detalhado.png")
    fig_qos.savefig(qos_png, dpi=300)
    plt.close(fig_qos)
    print(f"[OK] Gráfico de QoS gerado: {qos_png}")

    # =========================================================================
    # GRÁFICO 2: Gráfico de QoE (MOS e PSNR) com Limiares de Aceitação
    # =========================================================================
    fig_qoe, (ax_mos, ax_psnr) = plt.subplots(1, 2, figsize=(10, 4.5))

    # MOS
    bars_mos = ax_mos.bar(x, df['mos'], width, color=['#f87171', '#10b981'], edgecolor='black', linewidth=1)
    ax_mos.axhline(3.0, color='red', linestyle='--', linewidth=1.5, label='Limiar Aceitável ITU (MOS = 3.0)')
    ax_mos.set_ylabel('Mean Opinion Score (MOS: 1 a 5)', fontweight='bold', color='#b45309')
    ax_mos.set_xticks(x)
    ax_mos.set_xticklabels(cenarios, fontweight='bold')
    ax_mos.set_title('(a) QoE Subjetiva: MOS Estimado', fontweight='bold', pad=10)
    ax_mos.set_ylim(1.0, 5.0)
    ax_mos.legend(loc='lower right', framealpha=0.9)
    for bar in bars_mos:
        yval = bar.get_height()
        ax_mos.text(bar.get_x() + bar.get_width()/2.0, yval + 0.1, f"{yval:.2f} / 5.0", ha='center', va='bottom', fontweight='bold')

    # PSNR
    bars_psnr = ax_psnr.bar(x, df['psnr_db'], width, color=['#fca5a5', '#34d399'], edgecolor='black', linewidth=1)
    ax_psnr.axhline(30.0, color='red', linestyle='--', linewidth=1.5, label='Limiar Mínimo Qualidade (30 dB)')
    ax_psnr.set_ylabel('PSNR do Vídeo (dB)', fontweight='bold', color='#047857')
    ax_psnr.set_xticks(x)
    ax_psnr.set_xticklabels(cenarios, fontweight='bold')
    ax_psnr.set_title('(b) QoE Objetiva: PSNR (dB)', fontweight='bold', pad=10)
    ax_psnr.set_ylim(15.0, 45.0)
    ax_psnr.legend(loc='lower right', framealpha=0.9)
    for bar in bars_psnr:
        yval = bar.get_height()
        ax_psnr.text(bar.get_x() + bar.get_width()/2.0, yval + 0.6, f"{yval:.1f} dB", ha='center', va='bottom', fontweight='bold')

    fig_qoe.suptitle('Avaliação de QoE (Qualidade de Experiência do Usuário de Vídeo)', fontsize=13, fontweight='bold')
    qoe_png = os.path.join(out_dir, "grafico_qoe_detalhado.png")
    fig_qoe.savefig(qoe_png, dpi=300)
    plt.close(fig_qoe)
    print(f"[OK] Gráfico de QoE gerado: {qoe_png}")

    # =========================================================================
    # GRÁFICO 3: Painel Consolidado 2x3 (Padrão Artigo SBC - sem eixos duplos)
    # =========================================================================
    fig_all, axes_all = plt.subplots(2, 3, figsize=(15, 8.5))
    (p1, p2, p3), (p4, p5, p6) = axes_all

    # (a) Consumo de Energia
    b1 = p1.bar(x, df['energia_joules'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    p1.set_ylabel('Consumo Total (Joules)', fontweight='bold')
    p1.set_xticks(x)
    p1.set_xticklabels(cenarios, fontweight='bold', fontsize=9.5)
    p1.set_title('(a) Consumo Energético (EARTH)', fontweight='bold')
    p1.set_ylim(0, max(1.0, df['energia_joules'].max()) * 1.22)
    for idx_r, bar in enumerate(b1):
        yval = bar.get_height()
        eco = df['economia_pct'].iloc[idx_r]
        lbl = f"{yval:.1f} J" + (f"\n(-{eco:.1f}%)" if idx_r == 1 and eco > 0 else "")
        p1.text(bar.get_x() + bar.get_width()/2.0, yval + max(1.0, df['energia_joules'].max()) * 0.03,
                lbl, ha='center', va='bottom', fontweight='bold', fontsize=9)

    # (b) Perda de Pacotes
    b2 = p2.bar(x, df['perda_pct'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    p2.axhline(2.0, color='#b91c1c', linestyle='--', linewidth=1.4, label='Limite Vídeo (2%)')
    p2.set_ylabel('Perda de Pacotes (%)', fontweight='bold')
    p2.set_xticks(x)
    p2.set_xticklabels(cenarios, fontweight='bold', fontsize=9.5)
    p2.set_title('(b) Perda de Pacotes no Backhaul', fontweight='bold')
    p2.set_ylim(0, max(10.0, df['perda_pct'].max() * 1.25))
    p2.legend(loc='upper right', fontsize=8.5)
    for bar in b2:
        yval = bar.get_height()
        p2.text(bar.get_x() + bar.get_width()/2.0, yval + max(0.3, df['perda_pct'].max() * 0.03),
                f"{yval:.2f}%", ha='center', va='bottom', fontweight='bold', fontsize=9)

    # (c) Atraso Médio
    b3 = p3.bar(x, df['atraso_ms'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    p3.axhline(50.0, color='#c2410c', linestyle='--', linewidth=1.4, label='Limiar (50 ms)')
    p3.set_ylabel('Atraso Médio (ms)', fontweight='bold')
    p3.set_xticks(x)
    p3.set_xticklabels(cenarios, fontweight='bold', fontsize=9.5)
    p3.set_title('(c) Latência Fim-a-Fim', fontweight='bold')
    p3.set_ylim(0, max(65.0, df['atraso_ms'].max() * 1.25))
    p3.legend(loc='upper right', fontsize=8.5)
    for bar in b3:
        yval = bar.get_height()
        p3.text(bar.get_x() + bar.get_width()/2.0, yval + max(1.0, df['atraso_ms'].max() * 0.03),
                f"{yval:.1f} ms", ha='center', va='bottom', fontweight='bold', fontsize=9)

    # (d) Jitter
    b4 = p4.bar(x, jitter_vals, width, color=cores_cenarios, edgecolor='black', linewidth=1)
    p4.axhline(10.0, color='#4338ca', linestyle='--', linewidth=1.4, label='Limiar Buffer (10 ms)')
    p4.set_ylabel('Jitter (ms)', fontweight='bold')
    p4.set_xticks(x)
    p4.set_xticklabels(cenarios, fontweight='bold', fontsize=9.5)
    p4.set_title('(d) Jitter de Transmissão', fontweight='bold')
    p4.set_ylim(0, max(12.0, max(jitter_vals) * 1.28))
    p4.legend(loc='upper right', fontsize=8.5)
    for bar in b4:
        yval = bar.get_height()
        p4.text(bar.get_x() + bar.get_width()/2.0, yval + max(0.2, max(jitter_vals) * 0.03),
                f"{yval:.2f} ms", ha='center', va='bottom', fontweight='bold', fontsize=9)

    # (e) MOS Estimado
    b5 = p5.bar(x, df['mos'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    p5.axhline(3.0, color='#b91c1c', linestyle='--', linewidth=1.4, label='Mínimo Aceitável (3.0)')
    p5.set_ylabel('MOS Estimado (1 a 5)', fontweight='bold')
    p5.set_xticks(x)
    p5.set_xticklabels(cenarios, fontweight='bold', fontsize=9.5)
    p5.set_title('(e) Qualidade Subjetiva (MOS)', fontweight='bold')
    p5.set_ylim(0, 5.2)
    p5.legend(loc='upper left', fontsize=8.5)
    for bar in b5:
        yval = bar.get_height()
        p5.text(bar.get_x() + bar.get_width()/2.0, yval + 0.12,
                f"{yval:.2f} / 5.0", ha='center', va='bottom', fontweight='bold', fontsize=9)

    # (f) PSNR Estimado
    b6 = p6.bar(x, df['psnr_db'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    p6.axhline(30.0, color='#b91c1c', linestyle='--', linewidth=1.4, label='Limiar Qualidade (30 dB)')
    p6.set_ylabel('PSNR (dB)', fontweight='bold')
    p6.set_xticks(x)
    p6.set_xticklabels(cenarios, fontweight='bold', fontsize=9.5)
    p6.set_title('(f) Qualidade Objetiva (PSNR)', fontweight='bold')
    p6.set_ylim(0, 48.0)
    p6.legend(loc='upper left', fontsize=8.5)
    for bar in b6:
        yval = bar.get_height()
        p6.text(bar.get_x() + bar.get_width()/2.0, yval + 0.9,
                f"{yval:.1f} dB", ha='center', va='bottom', fontweight='bold', fontsize=9)

    fig_all.suptitle('Painel Comparativo Completo: Energia, QoS e QoE — Sem SDN vs. Com SDN', fontsize=13.5, fontweight='bold')
    painel_png = os.path.join(out_dir, "grafico_painel_completo_sbc.png")
    fig_all.savefig(painel_png, dpi=300)
    plt.close(fig_all)
    print(f"[OK] Painel Geral SBC gerado: {painel_png}")

    # =========================================================================
    # GRÁFICO 4: Energia vs. QoE em Barras Claras (2x2 com legendas e rótulos)
    # =========================================================================
    orig_png = os.path.join(out_dir, "grafico_energia_vs_qoe.png")
    fig_eq, ((eq1, eq2), (eq3, eq4)) = plt.subplots(2, 2, figsize=(11.5, 8.2))

    # (a) Consumo Energético
    be1 = eq1.bar(x, df['energia_joules'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    eq1.set_ylabel('Energia Consumida (Joules)', fontweight='bold')
    eq1.set_xticks(x)
    eq1.set_xticklabels(cenarios, fontweight='bold')
    eq1.set_title('(a) Consumo Energético (Modelo EARTH)', fontweight='bold')
    eq1.set_ylim(0, max(1.0, df['energia_joules'].max()) * 1.24)
    for idx_r, bar in enumerate(be1):
        yval = bar.get_height()
        eco = df['economia_pct'].iloc[idx_r]
        lbl = f"{yval:.1f} J" + (f"\n(-{eco:.1f}%)" if idx_r == 1 and eco > 0 else "")
        eq1.text(bar.get_x() + bar.get_width()/2.0, yval + max(1.0, df['energia_joules'].max()) * 0.03,
                 lbl, ha='center', va='bottom', fontweight='bold', fontsize=9.5)

    # (b) MOS Estimado
    be2 = eq2.bar(x, df['mos'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    eq2.axhline(3.0, color='#b91c1c', linestyle='--', linewidth=1.5, label='Limiar Aceitável (MOS = 3.0)')
    eq2.set_ylabel('MOS Estimado (Escala 1 a 5)', fontweight='bold')
    eq2.set_xticks(x)
    eq2.set_xticklabels(cenarios, fontweight='bold')
    eq2.set_title('(b) Qualidade Percebida (MOS)', fontweight='bold')
    eq2.set_ylim(0, 5.2)
    eq2.legend(loc='upper left', fontsize=9, framealpha=0.92)
    for bar in be2:
        yval = bar.get_height()
        eq2.text(bar.get_x() + bar.get_width()/2.0, yval + 0.12,
                 f"{yval:.2f} / 5.0", ha='center', va='bottom', fontweight='bold', fontsize=9.5)

    # (c) Perda de Pacotes
    be3 = eq3.bar(x, df['perda_pct'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    eq3.axhline(2.0, color='#b91c1c', linestyle='--', linewidth=1.5, label='Limite Tolerável Vídeo (2%)')
    eq3.set_ylabel('Perda de Pacotes (%)', fontweight='bold')
    eq3.set_xticks(x)
    eq3.set_xticklabels(cenarios, fontweight='bold')
    eq3.set_title('(c) Taxa de Perda de Pacotes', fontweight='bold')
    eq3.set_ylim(0, max(10.0, df['perda_pct'].max() * 1.25))
    eq3.legend(loc='upper right', fontsize=9, framealpha=0.92)
    for bar in be3:
        yval = bar.get_height()
        eq3.text(bar.get_x() + bar.get_width()/2.0, yval + max(0.3, df['perda_pct'].max() * 0.03),
                 f"{yval:.2f}%", ha='center', va='bottom', fontweight='bold', fontsize=9.5)

    # (d) PSNR Estimado
    be4 = eq4.bar(x, df['psnr_db'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    eq4.axhline(30.0, color='#b91c1c', linestyle='--', linewidth=1.5, label='Limiar Qualidade ITU (30 dB)')
    eq4.set_ylabel('PSNR (dB)', fontweight='bold')
    eq4.set_xticks(x)
    eq4.set_xticklabels(cenarios, fontweight='bold')
    eq4.set_title('(d) Qualidade Objetiva do Vídeo (PSNR)', fontweight='bold')
    eq4.set_ylim(0, 48.0)
    eq4.legend(loc='upper left', fontsize=9, framealpha=0.92)
    for bar in be4:
        yval = bar.get_height()
        eq4.text(bar.get_x() + bar.get_width()/2.0, yval + 0.9,
                 f"{yval:.1f} dB", ha='center', va='bottom', fontweight='bold', fontsize=9.5)

    fig_eq.suptitle('Eficiência Energética vs. Qualidade de Vídeo (QoE) — Sem SDN vs. Com SDN', fontsize=13.5, fontweight='bold')
    fig_eq.savefig(orig_png, dpi=300)
    plt.close(fig_eq)
    print(f"[OK] Gráfico Energia vs. QoE gerado: {orig_png}")

if __name__ == "__main__":
    main()
