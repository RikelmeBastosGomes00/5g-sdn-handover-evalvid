#!/usr/bin/env bash
set -e

# ==============================================================================
# Script de Comparação - Tema 4: Eficiência Energética vs. QoE de Vídeo (100 UEs)
# Executa Cenário 1 (Sem SDN) e Cenário 2 (Com SDN) dentro do Docker
# ==============================================================================

cd "$(dirname "$(readlink -f "$0")")"

echo "=========================================================================="
echo "  EXPERIMENTO TEMA 4: ENERGIA (EARTH) vs. QoE DE VIDEO (100 USUARIOS)"
echo "  ns-3.48 + 5G-LENA + OFSwitch13 + EvalVid"
echo "=========================================================================="
echo ""

OUT_DIR="./results"
mkdir -p "$OUT_DIR"

echo ">>> [1/2] Executando Cenário 1: SEM SDN (Baseline - Learning Switch)..."
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=0 --nUes=100 --bgRate=300kbps" | tee "$OUT_DIR/tema4_cenario1_sem_sdn.log"

echo ""
echo ">>> [2/2] Executando Cenário 2: COM SDN (Proposta - Priorização OpenFlow)..."
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=1 --nUes=100 --bgRate=300kbps" | tee "$OUT_DIR/tema4_cenario2_com_sdn.log"

echo ""
echo "=========================================================================="
echo "  RESUMO COMPARATIVO GERADO EM ./results/"
echo "  - Log Cenário 1: $OUT_DIR/tema4_cenario1_sem_sdn.log"
echo "  - Log Cenário 2: $OUT_DIR/tema4_cenario2_com_sdn.log"
echo "=========================================================================="
