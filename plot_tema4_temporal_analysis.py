#!/usr/bin/env python3
"""
Gera gráficos analíticos reais (Séries Temporais, Usuários por Antena,
Migração/Handover e Impacto no MOS) a partir dos logs das simulações 5G
com e sem SDN sob o Modelo de Energia EARTH.
Padrão visual: Sociedade Brasileira de Computação (SBC) / IEEE Transactions.
"""
import os
import re
import sys
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd


def find_log(out_dir, candidates):
    for name in candidates:
        path = os.path.join(out_dir, name)
        if os.path.exists(path) and os.path.getsize(path) > 0:
            return path
    return None


def parse_simulation_log(log_path):
    timeline_rows = []
    handover_rows = []
    ue_final_rows = []
    algo_events = []

    if not log_path or not os.path.exists(log_path):
        return (
            pd.DataFrame(),
            pd.DataFrame(),
            pd.DataFrame(),
            [],
        )

    re_tl = re.compile(
        r"\[TIMELINE\]\s+t=([0-9.]+)\s+active=(\d+)\s+power=([0-9.]+)\s+"
        r"energy=([0-9.]+)\s+loss=([0-9.]+)\s+delay=([0-9.]+)\s+jitter=([0-9.]+)\s+"
        r"thr=([0-9.]+)\s+psnr=([0-9.]+)\s+mos=([0-9.]+)\s+ues=([0-9,]+)\s+state=([0-9,]+)"
    )
    re_ho = re.compile(
        r"\[HANDOVER-EVENT\]\s+t=([0-9.]+)\s+imsi=(\d+)\s+from_gnb=(\d+)\s+to_gnb=(\d+)"
    )
    re_ue = re.compile(
        r"\[UE-FINAL\]\s+ue=(\d+)\s+imsi=(\d+)\s+migrated=(\d+)\s+"
        r"from_gnb=(-?\d+)\s+to_gnb=(-?\d+)\s+tx=(\d+)\s+rx=(\d+)\s+"
        r"loss=([0-9.]+)\s+delay=([0-9.]+)\s+mos=([0-9.]+)"
    )
    re_algo = re.compile(
        r"\[SDN-ALGO\s+t=([0-9.]+)s\]\s+POS-EXCLUSAO\s+gNB\s+(\d+):.*?MOS=([0-9.]+)"
    )

    with open(log_path, "r", encoding="utf-8", errors="ignore") as f:
        lines = f.readlines()

    for idx, line in enumerate(lines):
        m = re_tl.search(line)
        if m:
            ues = [int(x) for x in m.group(11).split(",")]
            states = [int(x) for x in m.group(12).split(",")]
            row = {
                "t": float(m.group(1)),
                "active": int(m.group(2)),
                "power": float(m.group(3)),
                "energy": float(m.group(4)),
                "loss": float(m.group(5)),
                "delay": float(m.group(6)),
                "jitter": float(m.group(7)),
                "thr": float(m.group(8)),
                "psnr": float(m.group(9)),
                "mos": float(m.group(10)),
            }
            for g, val in enumerate(ues):
                row[f"ue_gnb{g}"] = val
            for g, val in enumerate(states):
                row[f"state_gnb{g}"] = val
            timeline_rows.append(row)
            continue

        m = re_ho.search(line)
        if m:
            handover_rows.append({
                "t": float(m.group(1)),
                "imsi": int(m.group(2)),
                "from_gnb": int(m.group(3)),
                "to_gnb": int(m.group(4)),
            })
            continue

        m = re_ue.search(line)
        if m:
            ue_final_rows.append({
                "ue": int(m.group(1)),
                "imsi": int(m.group(2)),
                "migrated": int(m.group(3)),
                "from_gnb": int(m.group(4)),
                "to_gnb": int(m.group(5)),
                "tx": int(m.group(6)),
                "rx": int(m.group(7)),
                "loss": float(m.group(8)),
                "delay": float(m.group(9)),
                "mos": float(m.group(10)),
            })
            continue

        m = re_algo.search(line)
        if m:
            decision = "EXCLUIDA"
            if idx + 1 < len(lines) and "REATIVANDO" in lines[idx + 1]:
                decision = "REATIVADA"
            algo_events.append({
                "t": float(m.group(1)),
                "gnb": int(m.group(2)),
                "mos": float(m.group(3)),
                "decision": decision,
            })

    return (
        pd.DataFrame(timeline_rows),
        pd.DataFrame(handover_rows),
        pd.DataFrame(ue_final_rows),
        algo_events,
    )


def plot_users_per_antenna(df_sem, df_com, algo_events, out_dir):
    gnb_cols = [c for c in df_sem.columns if c.startswith("ue_gnb")]
    if not gnb_cols:
        gnb_cols = [c for c in df_com.columns if c.startswith("ue_gnb")]
    n_gnbs = len(gnb_cols)
    if n_gnbs == 0:
        return

    cmap = plt.get_cmap("tab10")
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(12, 8), sharex=True, sharey=True)

    if not df_sem.empty:
        for g in range(n_gnbs):
            ax1.plot(
                df_sem["t"],
                df_sem[f"ue_gnb{g}"],
                color=cmap(g % 10),
                linewidth=2.0,
                marker="o",
                markersize=3,
                label=f"gNB {g}",
            )
    ax1.set_title("(a) Sem SDN (Baseline): Usuários Conectados por Antena ao Longo do Tempo", fontweight="bold")
    ax1.set_ylabel("Número de UEs Conectados", fontweight="bold")
    ax1.legend(loc="upper right", ncol=5, fontsize=8.5, framealpha=0.9)

    if not df_com.empty:
        for g in range(n_gnbs):
            ax2.plot(
                df_com["t"],
                df_com[f"ue_gnb{g}"],
                color=cmap(g % 10),
                linewidth=2.0,
                marker="s",
                markersize=3,
                label=f"gNB {g}",
            )
        for ev in algo_events:
            color = "#059669" if ev["decision"] == "EXCLUIDA" else "#d97706"
            ls = "--" if ev["decision"] == "EXCLUIDA" else ":"
            ax2.axvline(ev["t"], color=color, linestyle=ls, linewidth=1.2, alpha=0.7)
    ax2.set_title(
        "(b) Com SDN (Algoritmo Iterativo + MOS > 3.0): Redistribuição de Usuários por Antena",
        fontweight="bold",
    )
    ax2.set_xlabel("Tempo de Simulação (s)", fontweight="bold")
    ax2.set_ylabel("Número de UEs Conectados", fontweight="bold")
    ax2.legend(loc="upper right", ncol=5, fontsize=8.5, framealpha=0.9)

    fig.suptitle(
        "Linha do Tempo de Usuários por Antena (10 gNBs, 100 UEs) — Sem SDN vs. Com SDN",
        fontsize=13,
        fontweight="bold",
    )
    path = os.path.join(out_dir, "grafico_linhas_usuarios_por_antena.png")
    fig.savefig(path, dpi=300)
    plt.close(fig)
    print(f"[OK] Gráfico de Usuários por Antena: {path}")


def plot_heatmap_users_antennas(df_sem, df_com, out_dir):
    gnb_cols = [c for c in df_com.columns if c.startswith("ue_gnb")]
    if not gnb_cols or df_sem.empty or df_com.empty:
        return

    mat_sem = df_sem[gnb_cols].to_numpy().T
    mat_com = df_com[gnb_cols].to_numpy().T
    vmax = max(int(mat_sem.max()), int(mat_com.max()), 1)

    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(12, 7.5), sharex=True)

    im1 = ax1.imshow(mat_sem, aspect="auto", cmap="YlOrRd", vmin=0, vmax=vmax)
    ax1.set_yticks(range(len(gnb_cols)))
    ax1.set_yticklabels([f"gNB {i}" for i in range(len(gnb_cols))])
    ax1.set_title("(a) Mapa de Calor Antena × Tempo — Sem SDN (Baseline)", fontweight="bold")
    fig.colorbar(im1, ax=ax1, label="UEs Conectados")

    im2 = ax2.imshow(mat_com, aspect="auto", cmap="YlGnBu", vmin=0, vmax=vmax)
    ax2.set_yticks(range(len(gnb_cols)))
    ax2.set_yticklabels([f"gNB {i}" for i in range(len(gnb_cols))])
    ax2.set_xticks(range(0, len(df_com), max(1, len(df_com) // 10)))
    ax2.set_xticklabels([f"{df_com['t'].iloc[i]:.1f}s" for i in range(0, len(df_com), max(1, len(df_com) // 10))])
    ax2.set_xlabel("Tempo de Simulação (s)", fontweight="bold")
    ax2.set_title("(b) Mapa de Calor Antena × Tempo — Com SDN (Sleep Mode Seletivo)", fontweight="bold")
    fig.colorbar(im2, ax=ax2, label="UEs Conectados")

    fig.suptitle(
        "Distribuição Espaço-Temporal de UEs nas 10 Antenas (0 = Antena em Sleep Mode)",
        fontsize=13,
        fontweight="bold",
    )
    path = os.path.join(out_dir, "grafico_heatmap_usuarios_antenas.png")
    fig.savefig(path, dpi=300)
    plt.close(fig)
    print(f"[OK] Heatmap Antenas × Tempo: {path}")


def plot_handover_migrations(ho_sem, ho_com, n_gnbs, out_dir):
    fig, axes = plt.subplots(1, 3, figsize=(15, 4.8))

    # (a) Handovers acumulados no tempo
    ax_t = axes[0]
    if not ho_sem.empty:
        s_sem = ho_sem.sort_values("t")
        ax_t.step(s_sem["t"], np.arange(1, len(s_sem) + 1), where="post", color="#ef4444", linewidth=2.3, label=f"Sem SDN ({len(s_sem)} HOs)")
    else:
        ax_t.plot([1, 16], [0, 0], color="#ef4444", linewidth=2.3, label="Sem SDN (0 HOs)")

    if not ho_com.empty:
        s_com = ho_com.sort_values("t")
        ax_t.step(s_com["t"], np.arange(1, len(s_com) + 1), where="post", color="#10b981", linewidth=2.3, label=f"Com SDN ({len(s_com)} HOs)")
    else:
        ax_t.plot([1, 16], [0, 0], color="#10b981", linewidth=2.3, label="Com SDN (0 HOs)")

    ax_t.set_xlabel("Tempo de Simulação (s)", fontweight="bold")
    ax_t.set_ylabel("Handovers X2 Acumulados", fontweight="bold")
    ax_t.set_title("(a) Evolução das Migrações (HO)", fontweight="bold")
    ax_t.legend(loc="upper left", fontsize=9)

    # (b) Matriz Origem -> Destino Sem SDN
    mat_sem = np.zeros((n_gnbs, n_gnbs), dtype=int)
    if not ho_sem.empty:
        for _, r in ho_sem.iterrows():
            if 0 <= r["from_gnb"] < n_gnbs and 0 <= r["to_gnb"] < n_gnbs:
                mat_sem[int(r["from_gnb"]), int(r["to_gnb"])] += 1

    # (c) Matriz Origem -> Destino Com SDN
    mat_com = np.zeros((n_gnbs, n_gnbs), dtype=int)
    if not ho_com.empty:
        for _, r in ho_com.iterrows():
            if 0 <= r["from_gnb"] < n_gnbs and 0 <= r["to_gnb"] < n_gnbs:
                mat_com[int(r["from_gnb"]), int(r["to_gnb"])] += 1

    vmax = max(int(mat_sem.max()), int(mat_com.max()), 1)
    for ax, mat, title, cmap in [
        (axes[1], mat_sem, "(b) Fluxo de Migração Sem SDN", "Reds"),
        (axes[2], mat_com, "(c) Fluxo de Migração Com SDN", "Greens"),
    ]:
        im = ax.imshow(mat, cmap=cmap, vmin=0, vmax=vmax)
        ax.set_xticks(range(n_gnbs))
        ax.set_yticks(range(n_gnbs))
        ax.set_xlabel("gNB Destino", fontweight="bold")
        ax.set_ylabel("gNB Origem", fontweight="bold")
        ax.set_title(title, fontweight="bold")
        for i in range(n_gnbs):
            for j in range(n_gnbs):
                if mat[i, j] > 0:
                    ax.text(j, i, str(mat[i, j]), ha="center", va="center", fontsize=8, fontweight="bold",
                            color="white" if mat[i, j] > vmax * 0.5 else "black")
        fig.colorbar(im, ax=ax, fraction=0.046, pad=0.04)

    fig.suptitle(
        "Migração de Usuários Entre Antenas (gNB Origem → gNB Destino)",
        fontsize=13,
        fontweight="bold",
    )
    path = os.path.join(out_dir, "grafico_migracao_usuarios_antenas.png")
    fig.savefig(path, dpi=300)
    plt.close(fig)
    print(f"[OK] Gráfico de Migração Entre Antenas: {path}")


def plot_mos_migrated_ues(ue_sem, ue_com, out_dir):
    if ue_sem.empty and ue_com.empty:
        return

    groups = []
    mos_means = []
    loss_means = []
    delay_means = []
    counts = []
    colors = []

    for label, df, c_mig, c_stay in [
        ("Sem SDN", ue_sem, "#dc2626", "#f87171"),
        ("Com SDN", ue_com, "#059669", "#34d399"),
    ]:
        if df.empty:
            continue
        stay = df[df["migrated"] == 0]
        mig = df[df["migrated"] == 1]

        groups.append(f"{label}\nPermaneceram\n(n={len(stay)})")
        mos_means.append(stay["mos"].mean() if len(stay) else 0.0)
        loss_means.append(stay["loss"].mean() if len(stay) else 0.0)
        delay_means.append(stay["delay"].mean() if len(stay) else 0.0)
        counts.append(len(stay))
        colors.append(c_stay)

        groups.append(f"{label}\nMigraram (HO)\n(n={len(mig)})")
        mos_means.append(mig["mos"].mean() if len(mig) else np.nan)
        loss_means.append(mig["loss"].mean() if len(mig) else np.nan)
        delay_means.append(mig["delay"].mean() if len(mig) else np.nan)
        counts.append(len(mig))
        colors.append(c_mig)

    x = np.arange(len(groups))
    fig, (ax_m, ax_l, ax_d) = plt.subplots(1, 3, figsize=(14.5, 4.8))

    for ax, vals, ylabel, title, limiar, llabel in [
        (ax_m, mos_means, "MOS Médio (1 a 5)", "(a) MOS dos UEs Migrados vs. Permanentes", 3.0, "Mínimo Aceitável (3.0)"),
        (ax_l, loss_means, "Perda Média (%)", "(b) Perda de Pacotes por Grupo", 2.0, "Limite Vídeo (2%)"),
        (ax_d, delay_means, "Atraso Médio (ms)", "(c) Latência por Grupo", 50.0, "Limiar (50 ms)"),
    ]:
        plot_vals = [0.0 if np.isnan(v) else v for v in vals]
        bars = ax.bar(x, plot_vals, width=0.55, color=colors, edgecolor="black", linewidth=0.9)
        ax.axhline(limiar, color="#b91c1c", linestyle="--", linewidth=1.4, label=llabel)
        ax.set_xticks(x)
        ax.set_xticklabels(groups, fontsize=8.5, fontweight="bold")
        ax.set_ylabel(ylabel, fontweight="bold")
        ax.set_title(title, fontweight="bold")
        ax.legend(loc="upper right", fontsize=8.5)
        for bar, orig in zip(bars, vals):
            txt = "N/A" if np.isnan(orig) else f"{orig:.2f}"
            ax.text(bar.get_x() + bar.get_width() / 2.0, bar.get_height() + 0.03 * max(1.0, max(plot_vals)),
                    txt, ha="center", va="bottom", fontsize=8.5, fontweight="bold")

    ax_m.set_ylim(0, 5.2)
    fig.suptitle(
        "Impacto da Migração de Antena (Handover X2) na QoE/QoS dos 100 UEs de Vídeo",
        fontsize=13,
        fontweight="bold",
    )
    path = os.path.join(out_dir, "grafico_mos_migracao_usuarios.png")
    fig.savefig(path, dpi=300)
    plt.close(fig)
    print(f"[OK] Gráfico MOS dos UEs Migrados: {path}")


def plot_temporal_qoe_qos_energy(df_sem, df_com, algo_events, out_dir):
    # 1) QoE Temporal (PSNR & MOS)
    fig1, (ax1a, ax1b) = plt.subplots(2, 1, figsize=(10.5, 7), sharex=True)
    if not df_sem.empty:
        ax1a.plot(df_sem["t"], df_sem["psnr"], color="#ef4444", linewidth=2.3, marker="s", markersize=3.5, label="Sem SDN (FIFO 25 Mbps)")
        ax1b.plot(df_sem["t"], df_sem["mos"], color="#dc2626", linewidth=2.3, marker="v", markersize=3.5, label="Sem SDN (FIFO 25 Mbps)")
    if not df_com.empty:
        ax1a.plot(df_com["t"], df_com["psnr"], color="#10b981", linewidth=2.3, marker="o", markersize=3.5, label="Com SDN (OpenFlow + Sleep Seletivo)")
        ax1b.plot(df_com["t"], df_com["mos"], color="#059669", linewidth=2.3, marker="^", markersize=3.5, label="Com SDN (OpenFlow + Sleep Seletivo)")

    for ev in algo_events:
        c = "#059669" if ev["decision"] == "EXCLUIDA" else "#d97706"
        ax1a.axvline(ev["t"], color=c, linestyle=":", linewidth=1.2, alpha=0.7)
        ax1b.axvline(ev["t"], color=c, linestyle=":", linewidth=1.2, alpha=0.7)

    ax1a.axhline(30.0, color="#b91c1c", linestyle="--", linewidth=1.4, label="Limiar Qualidade ITU (30 dB)")
    ax1a.set_ylabel("PSNR (dB)", fontweight="bold")
    ax1a.set_title("(a) Evolução Temporal Real do PSNR (100 UEs de Vídeo)", fontweight="bold")
    ax1a.set_ylim(15, 45)
    ax1a.legend(loc="lower left", fontsize=9)

    ax1b.axhline(3.0, color="#b91c1c", linestyle="--", linewidth=1.4, label="Limiar Aceitável (MOS = 3.0)")
    ax1b.set_xlabel("Tempo de Simulação (s)", fontweight="bold")
    ax1b.set_ylabel("MOS (1 a 5)", fontweight="bold")
    ax1b.set_title("(b) Evolução Temporal Real do MOS + Decisões do Algoritmo SDN", fontweight="bold")
    ax1b.set_ylim(0.8, 4.8)
    ax1b.legend(loc="lower left", fontsize=9)

    p1 = os.path.join(out_dir, "grafico_linhas_qoe_temporal.png")
    fig1.savefig(p1, dpi=300)
    plt.close(fig1)
    print(f"[OK] Gráfico QoE Temporal Real: {p1}")

    # 2) Energia EARTH Temporal
    fig2, (ax2a, ax2b) = plt.subplots(2, 1, figsize=(10.5, 7), sharex=True)
    if not df_sem.empty:
        ax2a.plot(df_sem["t"], df_sem["power"], color="#ef4444", linewidth=2.3, marker="s", markersize=3.5, label="Sem SDN — Potência (W)")
        ax2b.plot(df_sem["t"], df_sem["energy"], color="#ef4444", linewidth=2.3, marker="s", markersize=3.5, label="Sem SDN — Energia Acumulada (J)")
    if not df_com.empty:
        ax2a.plot(df_com["t"], df_com["power"], color="#2563eb", linewidth=2.3, marker="o", markersize=3.5, label="Com SDN — Potência (W)")
        ax2b.plot(df_com["t"], df_com["energy"], color="#10b981", linewidth=2.3, marker="^", markersize=3.5, label="Com SDN — Energia Acumulada (J)")

    ax2a.set_ylabel("Potência Instantânea (W)", fontweight="bold")
    ax2a.set_title("(a) Consumo Instantâneo EARTH (10 gNBs)", fontweight="bold")
    ax2a.legend(loc="upper right", fontsize=9)

    ax2b.set_xlabel("Tempo de Simulação (s)", fontweight="bold")
    ax2b.set_ylabel("Energia Acumulada (Joules)", fontweight="bold")
    ax2b.set_title("(b) Energia Total Acumulada ao Longo da Simulação", fontweight="bold")
    ax2b.legend(loc="upper left", fontsize=9)

    p2 = os.path.join(out_dir, "grafico_linhas_energia_temporal.png")
    fig2.savefig(p2, dpi=300)
    plt.close(fig2)
    print(f"[OK] Gráfico Energia Temporal Real: {p2}")

    # 3) QoS Temporal (Atraso, Jitter, Perda)
    fig3, (ax3a, ax3b) = plt.subplots(2, 1, figsize=(10.5, 7), sharex=True)
    if not df_sem.empty:
        ax3a.plot(df_sem["t"], df_sem["delay"], color="#dc2626", linewidth=2.3, marker="s", markersize=3.5, label="Sem SDN — Atraso (ms)")
        ax3b.plot(df_sem["t"], df_sem["loss"], color="#b91c1c", linewidth=2.3, marker="s", markersize=3.5, label="Sem SDN — Perda (%)")
    if not df_com.empty:
        ax3a.plot(df_com["t"], df_com["delay"], color="#10b981", linewidth=2.3, marker="o", markersize=3.5, label="Com SDN — Atraso (ms)")
        ax3b.plot(df_com["t"], df_com["loss"], color="#059669", linewidth=2.3, marker="o", markersize=3.5, label="Com SDN — Perda (%)")

    ax3a.axhline(50.0, color="#c2410c", linestyle="--", linewidth=1.4, label="Limiar Interatividade (50 ms)")
    ax3a.set_ylabel("Atraso Médio (ms)", fontweight="bold")
    ax3a.set_title("(a) Latência Fim-a-Fim na Janela Temporal", fontweight="bold")
    ax3a.legend(loc="upper left", fontsize=9)

    ax3b.axhline(2.0, color="#b91c1c", linestyle="--", linewidth=1.4, label="Limite Tolerável Vídeo (2%)")
    ax3b.set_xlabel("Tempo de Simulação (s)", fontweight="bold")
    ax3b.set_ylabel("Perda de Pacotes (%)", fontweight="bold")
    ax3b.set_title("(b) Taxa de Perda de Pacotes na Janela Temporal", fontweight="bold")
    ax3b.legend(loc="upper left", fontsize=9)

    p3 = os.path.join(out_dir, "grafico_linhas_qos_temporal.png")
    fig3.savefig(p3, dpi=300)
    plt.close(fig3)
    print(f"[OK] Gráfico QoS Temporal Real: {p3}")

    # 4) Painel 4x1 Consolidado
    fig4, axes = plt.subplots(4, 1, figsize=(11, 12), sharex=True)
    if not df_sem.empty:
        axes[0].step(df_sem["t"], df_sem["active"], where="post", color="#ef4444", linewidth=2.2, label="Sem SDN — gNBs Ativas")
        axes[1].plot(df_sem["t"], df_sem["loss"], color="#ef4444", linewidth=2.2, label="Sem SDN — Perda (%)")
        axes[2].plot(df_sem["t"], df_sem["mos"], color="#ef4444", linewidth=2.2, label="Sem SDN — MOS")
        axes[3].plot(df_sem["t"], df_sem["power"], color="#ef4444", linewidth=2.2, label="Sem SDN — Potência (W)")
    if not df_com.empty:
        axes[0].step(df_com["t"], df_com["active"], where="post", color="#10b981", linewidth=2.2, label="Com SDN — gNBs Ativas")
        axes[1].plot(df_com["t"], df_com["loss"], color="#10b981", linewidth=2.2, label="Com SDN — Perda (%)")
        axes[2].plot(df_com["t"], df_com["mos"], color="#10b981", linewidth=2.2, label="Com SDN — MOS")
        axes[3].plot(df_com["t"], df_com["power"], color="#2563eb", linewidth=2.2, label="Com SDN — Potência (W)")

    axes[0].set_ylabel("gNBs Ativas", fontweight="bold")
    axes[0].set_title("(1) Antenas Ativas ao Longo da Execução do Algoritmo SDN", fontweight="bold")
    axes[0].legend(loc="upper right", fontsize=9)

    axes[1].set_ylabel("Perda (%)", fontweight="bold")
    axes[1].set_title("(2) Degradação na Rede (Perda de Pacotes)", fontweight="bold")
    axes[1].legend(loc="upper right", fontsize=9)

    axes[2].axhline(3.0, color="#b91c1c", linestyle="--", linewidth=1.3, label="Limiar MOS = 3.0")
    axes[2].set_ylabel("MOS (1 a 5)", fontweight="bold")
    axes[2].set_ylim(0.8, 4.8)
    axes[2].set_title("(3) Qualidade Percebida (MOS)", fontweight="bold")
    axes[2].legend(loc="lower left", fontsize=9)

    axes[3].set_ylabel("Potência (W)", fontweight="bold")
    axes[3].set_xlabel("Tempo de Simulação (s)", fontweight="bold")
    axes[3].set_title("(4) Economia Energética (Modelo EARTH)", fontweight="bold")
    axes[3].legend(loc="upper right", fontsize=9)

    fig4.suptitle(
        "Painel Temporal Completo — Sem SDN vs. Com SDN + Algoritmo Iterativo",
        fontsize=13,
        fontweight="bold",
    )
    p4 = os.path.join(out_dir, "grafico_painel_temporal_completo.png")
    fig4.savefig(p4, dpi=300)
    plt.close(fig4)
    print(f"[OK] Painel Temporal Completo: {p4}")


def plot_users_mos_psnr_correlation(df_sem, df_com, out_dir):
    """
    Visualização rica combinando Usuários por Antena, MOS e PSNR:
      (a) Scatter multivariado: Concentração máx. de UEs por antena × MOS × PSNR (cor) × gNBs ativas (tamanho)
      (b) Distribuição (Boxplot + pontos individuais) de UEs nas 10 antenas: Sem SDN vs Com SDN
      (c) Evolução conjunta (Área empilhada de UEs por antena + MOS/PSNR sobrepostos) no cenário Com SDN
    """
    gnb_cols = [c for c in (df_com.columns if not df_com.empty else df_sem.columns) if c.startswith("ue_gnb")]
    if not gnb_cols or (df_sem.empty and df_com.empty):
        return

    fig = plt.figure(figsize=(15, 9.5), constrained_layout=True)
    gs = fig.add_gridspec(2, 2, height_ratios=[1.05, 1.0])
    ax_scat = fig.add_subplot(gs[0, 0])
    ax_dist = fig.add_subplot(gs[0, 1])
    ax_combo = fig.add_subplot(gs[1, :])

    # --- (a) Scatter multivariado: Carga máx. por antena vs MOS, colorido por PSNR ---
    sc_ref = None
    for df, label, marker, edge in [
        (df_sem, "Sem SDN (Baseline)", "X", "#991b1b"),
        (df_com, "Com SDN (Proposta)", "o", "#065f46"),
    ]:
        if df.empty:
            continue
        max_ues = df[gnb_cols].max(axis=1)
        sizes = 40 + df["active"] * 14
        sc = ax_scat.scatter(
            max_ues,
            df["mos"],
            c=df["psnr"],
            s=sizes,
            cmap="RdYlGn",
            vmin=18,
            vmax=42,
            marker=marker,
            edgecolors=edge,
            linewidths=1.0,
            alpha=0.88,
            label=f"{label} (tam = gNBs ativas)",
        )
        sc_ref = sc

    if sc_ref is not None:
        cbar = fig.colorbar(sc_ref, ax=ax_scat, pad=0.02)
        cbar.set_label("PSNR (dB)", fontweight="bold")
    ax_scat.axhline(3.0, color="#b91c1c", linestyle="--", linewidth=1.3, label="Limiar MOS = 3.0")
    ax_scat.set_xlabel("Máximo de UEs Concentrados em Uma Antena", fontweight="bold")
    ax_scat.set_ylabel("MOS (1 a 5)", fontweight="bold")
    ax_scat.set_ylim(0.7, 4.9)
    ax_scat.set_title("(a) Concentração de UEs/Antena × MOS × PSNR (cada ponto = instante t)", fontweight="bold")
    ax_scat.legend(loc="lower left", fontsize=8, framealpha=0.92)

    # --- (b) Distribuição de UEs por Antena (Boxplot + Jitter dos 10 gNBs no estado final vs inicial) ---
    box_data = []
    box_labels = []
    box_colors = []
    for df, prefix, c in [(df_sem, "Sem SDN", "#f87171"), (df_com, "Com SDN", "#34d399")]:
        if df.empty:
            continue
        init_vals = df[gnb_cols].iloc[0].values
        final_vals = df[gnb_cols].iloc[-1].values
        box_data.extend([init_vals, final_vals])
        box_labels.extend([f"{prefix}\nInicial", f"{prefix}\nFinal"])
        box_colors.extend(["#cbd5e1", c])

    if box_data:
        bp = ax_dist.boxplot(box_data, patch_artist=True, widths=0.5, showfliers=False)
        for patch, color in zip(bp["boxes"], box_colors):
            patch.set_facecolor(color)
            patch.set_alpha(0.75)
        for median in bp["medians"]:
            median.set_color("#0f172a")
            median.set_linewidth(2.0)
        rng = np.random.default_rng(42)
        for idx_b, vals in enumerate(box_data, start=1):
            jitter_x = rng.normal(idx_b, 0.06, size=len(vals))
            ax_dist.scatter(jitter_x, vals, color="#1e293b", s=28, zorder=3, alpha=0.85)
        ax_dist.set_xticks(range(1, len(box_labels) + 1))
        ax_dist.set_xticklabels(box_labels, fontsize=9, fontweight="bold")
        ax_dist.set_ylabel("UEs por Antena (gNB 0..9)", fontweight="bold")
        ax_dist.set_title("(b) Distribuição de Usuários nas 10 Antenas (cada ponto = 1 gNB)", fontweight="bold")

    # --- (c) Área Empilhada (UEs por Antena) + Curvas Reais de MOS e PSNR (Com SDN) ---
    df_ref = df_com if not df_com.empty else df_sem
    tag_ref = "Com SDN" if not df_com.empty else "Sem SDN"
    cmap10 = plt.get_cmap("tab10")
    ys = [df_ref[c].values for c in gnb_cols]
    ax_combo.stackplot(
        df_ref["t"].values,
        *ys,
        labels=[f"gNB {i}" for i in range(len(gnb_cols))],
        colors=[cmap10(i % 10) for i in range(len(gnb_cols))],
        alpha=0.55,
    )
    ax_combo.set_xlabel("Tempo de Simulação (s)", fontweight="bold")
    ax_combo.set_ylabel("Total de UEs Distribuídos nas Antenas", fontweight="bold")
    ax_combo.set_ylim(0, 115)

    ax_qoe = ax_combo.twinx()
    l1 = ax_qoe.plot(df_ref["t"], df_ref["psnr"], color="#1d4ed8", linewidth=2.5, marker="o", markersize=4, label="PSNR (dB)")
    l2 = ax_qoe.plot(df_ref["t"], df_ref["mos"] * 8.0, color="#0f172a", linewidth=2.5, linestyle="--", marker="^", markersize=4, label="MOS × 8 (escala)")
    ax_qoe.axhline(30.0, color="#b91c1c", linestyle=":", linewidth=1.4, label="Limiar PSNR (30 dB)")
    ax_qoe.set_ylabel("PSNR (dB) / MOS (×8)", fontweight="bold", color="#1d4ed8")
    ax_qoe.set_ylim(10, 48)

    h1, lab1 = ax_combo.get_legend_handles_labels()
    h2, lab2 = ax_qoe.get_legend_handles_labels()
    ax_combo.legend(h1 + h2, lab1 + lab2, loc="upper left", ncol=7, fontsize=7.8, framealpha=0.9)
    ax_combo.set_title(
        f"(c) Visão Conjunta ({tag_ref}): Distribuição de UEs nas 10 Antenas + Evolução de PSNR e MOS",
        fontweight="bold",
    )

    fig.suptitle(
        "Análise Multidimensional: Usuários por Antena × MOS × PSNR",
        fontsize=14,
        fontweight="bold",
    )
    path = os.path.join(out_dir, "grafico_correlacao_usuarios_qoe.png")
    fig.savefig(path, dpi=300)
    plt.close(fig)
    print(f"[OK] Gráfico Multidimensional Usuários × MOS × PSNR: {path}")


def generate_all_for_pair(sem_log, com_log, target_dir):
    os.makedirs(target_dir, exist_ok=True)
    df_sem, ho_sem, ue_sem, _ = parse_simulation_log(sem_log)
    df_com, ho_com, ue_com, algo_events = parse_simulation_log(com_log)

    if df_sem.empty and df_com.empty:
        return None

    n_gnbs = len([c for c in (df_com.columns if not df_com.empty else df_sem.columns) if c.startswith("ue_gnb")])
    plot_users_per_antenna(df_sem, df_com, algo_events, target_dir)
    plot_heatmap_users_antennas(df_sem, df_com, target_dir)
    plot_handover_migrations(ho_sem, ho_com, max(n_gnbs, 10), target_dir)
    plot_mos_migrated_ues(ue_sem, ue_com, target_dir)
    plot_temporal_qoe_qos_energy(df_sem, df_com, algo_events, target_dir)
    plot_users_mos_psnr_correlation(df_sem, df_com, target_dir)
    return ue_sem, ue_com, ho_sem, ho_com


def plot_bitrate_migration_comparison(per_br_stats, out_dir):
    if not per_br_stats:
        return

    bitrates = sorted(per_br_stats.keys(), key=lambda b: int(b.rstrip("k")))
    x = [int(b.rstrip("k")) for b in bitrates]

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(13, 5))

    for cen, key, color, marker in [
        ("Sem SDN — Permaneceram", ("sem", 0), "#f87171", "o"),
        ("Sem SDN — Migraram (HO)", ("sem", 1), "#dc2626", "s"),
        ("Com SDN — Permaneceram", ("com", 0), "#34d399", "^"),
        ("Com SDN — Migraram (HO)", ("com", 1), "#059669", "D"),
    ]:
        ys = [per_br_stats[b].get(key, np.nan) for b in bitrates]
        if any(not np.isnan(v) for v in ys):
            ax1.plot(x, ys, color=color, marker=marker, linewidth=2.2, label=cen)

    ax1.axhline(3.0, color="#b91c1c", linestyle="--", linewidth=1.4, label="Limiar MOS = 3.0")
    ax1.set_xlabel("Bitrate do Vídeo (kbps)", fontweight="bold")
    ax1.set_ylabel("MOS Médio (1 a 5)", fontweight="bold")
    ax1.set_ylim(0.8, 4.8)
    ax1.set_title("(a) MOS por Bitrate: UEs Migrados vs. Permanentes", fontweight="bold")
    ax1.legend(loc="lower left", fontsize=8.5)

    ho_sem_cnt = [per_br_stats[b].get("ho_sem", 0) for b in bitrates]
    ho_com_cnt = [per_br_stats[b].get("ho_com", 0) for b in bitrates]
    idx = np.arange(len(bitrates))
    w = 0.36
    ax2.bar(idx - w / 2, ho_sem_cnt, w, color="#ef4444", edgecolor="black", label="Sem SDN (Handovers)")
    ax2.bar(idx + w / 2, ho_com_cnt, w, color="#10b981", edgecolor="black", label="Com SDN (Handovers)")
    ax2.set_xticks(idx)
    ax2.set_xticklabels(bitrates, fontweight="bold")
    ax2.set_xlabel("Bitrate do Vídeo", fontweight="bold")
    ax2.set_ylabel("Total de Handovers X2", fontweight="bold")
    ax2.set_title("(b) Total de Migrações (Handovers) por Bitrate", fontweight="bold")
    ax2.legend(loc="upper right", fontsize=9)

    fig.suptitle(
        "Variação de Bitrates (192k–1024k): Impacto nas Migrações e no MOS",
        fontsize=13,
        fontweight="bold",
    )
    path = os.path.join(out_dir, "grafico_comparativo_migracao_bitrates.png")
    fig.savefig(path, dpi=300)
    plt.close(fig)
    print(f"[OK] Gráfico Comparativo de Migração por Bitrate: {path}")


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else "./results/tema4_energia_qoe"
    os.makedirs(out_dir, exist_ok=True)

    plt.rcParams.update({
        "font.size": 10.5,
        "font.family": "sans-serif",
        "figure.autolayout": True,
        "axes.grid": True,
        "grid.alpha": 0.35,
        "grid.linestyle": "--",
        "axes.axisbelow": True,
    })

    sem_log = find_log(out_dir, ["sem_sdn.log", "sim_sem_sdn.log", "sem_sdn_500k.log", "sim_sem_sdn_500k.log"])
    com_log = find_log(out_dir, ["com_sdn.log", "sim_com_sdn.log", "com_sdn_500k.log", "sim_com_sdn_500k.log"])

    res_main = generate_all_for_pair(sem_log, com_log, out_dir)
    if res_main is None:
        print(f"[AVISO] Nenhum dado [TIMELINE] encontrado nos logs principais em {out_dir}.")

    bitrates = ["192k", "256k", "384k", "500k", "1024k"]
    per_br_stats = {}
    for br in bitrates:
        s_br = find_log(out_dir, [f"sem_sdn_{br}.log", f"sim_sem_sdn_{br}.log"])
        c_br = find_log(out_dir, [f"com_sdn_{br}.log", f"sim_com_sdn_{br}.log"])
        if s_br or c_br:
            res = generate_all_for_pair(s_br, c_br, os.path.join(out_dir, "bitrates", br))
            if res is not None:
                ue_sem, ue_com, ho_sem, ho_com = res
                st = {"ho_sem": len(ho_sem), "ho_com": len(ho_com)}
                for tag, df_u in [("sem", ue_sem), ("com", ue_com)]:
                    if not df_u.empty:
                        for mflag in (0, 1):
                            sub = df_u[df_u["migrated"] == mflag]
                            if len(sub) > 0:
                                st[(tag, mflag)] = sub["mos"].mean()
                per_br_stats[br] = st

    plot_bitrate_migration_comparison(per_br_stats, out_dir)


if __name__ == "__main__":
    main()
