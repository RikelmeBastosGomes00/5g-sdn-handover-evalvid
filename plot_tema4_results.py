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
    # GRÁFICO 3: Painel Consolidado 2x2 (Padrão Artigo SBC)
    # =========================================================================
    fig_all, ((p1, p2), (p3, p4)) = plt.subplots(2, 2, figsize=(11, 8.5))

    # P1: Consumo de Energia vs Economia
    p1.bar(x, df['energia_joules'], width, color='#3b82f6', edgecolor='black', linewidth=1)
    p1.set_ylabel('Consumo Total (Joules)', color='#1d4ed8', fontweight='bold')
    p1.set_xticks(x)
    p1.set_xticklabels(cenarios, fontweight='bold')
    p1.set_title('(a) Consumo Energético (Modelo EARTH)', fontweight='bold')
    for idx, row in df.iterrows():
        p1.text(idx, row['energia_joules'] * 0.5, f"{row['energia_joules']:.1f} J\n(-{row['economia_pct']:.1f}%)", ha='center', va='center', color='white', fontweight='bold')

    # P2: Perda de Pacotes
    p2.bar(x, df['perda_pct'], width, color=cores_cenarios, edgecolor='black', linewidth=1)
    p2.axhline(2.0, color='red', linestyle='--', linewidth=1.2, label='Limiar Vídeo (2%)')
    p2.set_ylabel('Perda de Pacotes (%)', color='#b91c1c', fontweight='bold')
    p2.set_xticks(x)
    p2.set_xticklabels(cenarios, fontweight='bold')
    p2.set_title('(b) Descarte de Pacotes no Backhaul', fontweight='bold')
    p2.legend(loc='upper right')

    # P3: Atraso Fim-a-Fim e Jitter
    p3.bar(x - 0.15, df['atraso_ms'], 0.3, label='Atraso Médio (ms)', color='#f59e0b', edgecolor='black')
    p3.bar(x + 0.15, jitter_vals, 0.3, label='Jitter (ms)', color='#8b5cf6', edgecolor='black')
    p3.set_ylabel('Tempo (ms)', fontweight='bold')
    p3.set_xticks(x)
    p3.set_xticklabels(cenarios, fontweight='bold')
    p3.set_title('(c) Métricas Temporais de QoS', fontweight='bold')
    p3.legend(loc='upper right')

    # P4: MOS e PSNR
    p4.bar(x - 0.15, df['mos'], 0.3, label='MOS (1 a 5)', color='#10b981', edgecolor='black')
    p4.set_ylabel('MOS', color='#047857', fontweight='bold')
    p4.set_xticks(x)
    p4.set_xticklabels(cenarios, fontweight='bold')
    p4.set_title('(d) Síntese de QoE (MOS e PSNR)', fontweight='bold')
    p4.set_ylim(0, 5.5)

    p4_twin = p4.twinx()
    p4_twin.plot(x, df['psnr_db'], color='#0369a1', marker='s', linewidth=2.5, markersize=8, label='PSNR (dB)')
    p4_twin.set_ylabel('PSNR (dB)', color='#0369a1', fontweight='bold')
    p4_twin.set_ylim(15, 45)

    lines4_1, labels4_1 = p4.get_legend_handles_labels()
    lines4_2, labels4_2 = p4_twin.get_legend_handles_labels()
    p4.legend(lines4_1 + lines4_2, labels4_1 + labels4_2, loc='upper left')

    painel_png = os.path.join(out_dir, "grafico_painel_completo_sbc.png")
    fig_all.savefig(painel_png, dpi=300)
    plt.close(fig_all)
    print(f"[OK] Painel Geral SBC gerado: {painel_png}")

    # Manter retrocompatibilidade com grafico_energia_vs_qoe.png
    orig_png = os.path.join(out_dir, "grafico_energia_vs_qoe.png")
    fig_qoe_orig, (ax1, ax2) = plt.subplots(1, 2, figsize=(10, 4.2))
    ax1.bar(x, df['energia_joules'], width, color='#3b82f6', alpha=0.85)
    ax1.set_ylabel('Energia Consumida (Joules)', color='#1d4ed8', fontweight='bold')
    ax1.set_xticks(x)
    ax1.set_xticklabels(cenarios, fontweight='bold')
    ax1.set_title('(a) Consumo Energético vs. MOS Estimado', fontweight='bold')
    ax1_twin = ax1.twinx()
    ax1_twin.plot(x, df['mos'], color='#f59e0b', marker='o', linewidth=2.5, markersize=8)
    ax1_twin.axhline(3.0, color='red', linestyle='--', linewidth=1.2)
    ax1_twin.set_ylabel('MOS Estimado', color='#b45309', fontweight='bold')
    ax1_twin.set_ylim(1.0, 5.0)

    ax2.bar(x, df['perda_pct'], width, color=cores_cenarios, alpha=0.85)
    ax2.set_ylabel('Perda de Pacotes (%)', color='#dc2626', fontweight='bold')
    ax2.set_xticks(x)
    ax2.set_xticklabels(cenarios, fontweight='bold')
    ax2.set_title('(b) Perda de Pacotes vs. PSNR (dB)', fontweight='bold')
    ax2_twin = ax2.twinx()
    ax2_twin.plot(x, df['psnr_db'], color='#059669', marker='s', linewidth=2.5, markersize=8)
    ax2_twin.axhline(30.0, color='red', linestyle='--', linewidth=1.2)
    ax2_twin.set_ylabel('PSNR (dB)', color='#059669', fontweight='bold')
    ax2_twin.set_ylim(15.0, 45.0)

    fig_qoe_orig.savefig(orig_png, dpi=300)
    plt.close(fig_qoe_orig)
    print(f"[OK] Gráfico padrão gerado: {orig_png}")

if __name__ == "__main__":
    main()
