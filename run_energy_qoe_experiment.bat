@echo off
REM ==============================================================================
REM Script de Execução Automatizada - Tema 4: Eficiência Energética vs. QoE (Windows)
REM ==============================================================================

echo ==========================================================================
echo   EXPERIMENTO TEMA 4: ENERGIA (EARTH) vs. QoE DE VIDEO (100 UEs)
echo   ns-3.48 + 5G-LENA NR + OFSwitch13 + EvalVid
echo ==========================================================================
echo.

if not exist results\tema4_energia_qoe mkdir results\tema4_energia_qoe

echo [1/2] Executando Cenario 1: SEM GERENCIA SDN (sdn-5g-energy-baseline)...
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-baseline --nUes=100 --bgRate=300kbps" > results\tema4_energia_qoe\sim_sem_sdn.log 2>&1
if errorlevel 1 (
    echo Fallback para sdn-5g-energy-qoe...
    docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=0 --nUes=100 --bgRate=300kbps" > results\tema4_energia_qoe\sim_sem_sdn.log 2>&1
)
type results\tema4_energia_qoe\sim_sem_sdn.log

echo.
echo [2/2] Executando Cenario 2: COM GERENCIA SDN (sdn-5g-energy-sdn)...
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-sdn --nUes=100 --bgRate=300kbps" > results\tema4_energia_qoe\sim_com_sdn.log 2>&1
if errorlevel 1 (
    echo Fallback para sdn-5g-energy-qoe...
    docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=1 --nUes=100 --bgRate=300kbps" > results\tema4_energia_qoe\sim_com_sdn.log 2>&1
)
type results\tema4_energia_qoe\sim_com_sdn.log

echo.
echo ==========================================================================
echo   Experimento concluido! Logs salvos em .\results\tema4_energia_qoe\
echo ==========================================================================
