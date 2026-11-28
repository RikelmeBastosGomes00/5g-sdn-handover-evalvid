@echo off
REM ==============================================================================
REM Script de Comparação - Tema 4: Eficiência Energética vs. QoE de Vídeo (Windows)
REM ==============================================================================

echo ==========================================================================
echo   EXPERIMENTO TEMA 4: ENERGIA (EARTH) vs. QoE DE VIDEO (100 USUARIOS)
echo   ns-3.48 + 5G-LENA + OFSwitch13 + EvalVid
echo ==========================================================================
echo.

if not exist results mkdir results

echo [1/2] Executando Cenario 1: SEM SDN (Baseline - Learning Switch)...
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=0 --nUes=100 --bgRate=300kbps" > results\tema4_cenario1_sem_sdn.log 2>&1
type results\tema4_cenario1_sem_sdn.log

echo.
echo [2/2] Executando Cenario 2: COM SDN (Proposta - Priorizacao OpenFlow)...
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=1 --nUes=100 --bgRate=300kbps" > results\tema4_cenario2_com_sdn.log 2>&1
type results\tema4_cenario2_com_sdn.log

echo.
echo ==========================================================================
echo   Experimento concluido! Logs salvos em .\results\
echo ==========================================================================
