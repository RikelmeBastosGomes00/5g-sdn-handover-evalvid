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

echo [0/2] Garantindo trace de video H.264 (600 frames / 20s) no volume ./results...
docker compose run --rm ns3-sim bash -c "if [ ! -s /sim/ns-3.48/results/tema4_energia_qoe/st_akiyo_h264.st ]; then ffmpeg -y -v panic -stream_loop 1 -i akiyo_cif.y4m -c:v libx264 -b:v 500k -bf 0 -g 30 -an /tmp/akiyo_h264.mp4 && MP4Box -hint -mtu 1024 /tmp/akiyo_h264.mp4 >/dev/null 2>&1 && mp4trace -f -s 10.1.1.2 4000 1024 /tmp/akiyo_h264.mp4 > /sim/ns-3.48/results/tema4_energia_qoe/st_akiyo_h264.st; fi"

echo [1/2] Executando Cenario 1: SEM GERENCIA SDN (sdn-5g-energy-baseline)...
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-baseline --nGnbs=10 --nUes=100 --bgRate=300kbps --simTime=16.0 --traceFile=/sim/ns-3.48/results/tema4_energia_qoe/st_akiyo_h264.st" > results\tema4_energia_qoe\sim_sem_sdn.log 2>&1
if errorlevel 1 (
    echo Fallback para sdn-5g-energy-qoe...
    docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=0 --nGnbs=10 --nUes=100 --bgRate=300kbps --simTime=16.0 --traceFile=/sim/ns-3.48/results/tema4_energia_qoe/st_akiyo_h264.st" > results\tema4_energia_qoe\sim_sem_sdn.log 2>&1
)
type results\tema4_energia_qoe\sim_sem_sdn.log

echo.
echo [2/2] Executando Cenario 2: COM GERENCIA SDN (sdn-5g-energy-sdn)...
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-sdn --nGnbs=10 --nUes=100 --bgRate=300kbps --simTime=16.0 --traceFile=/sim/ns-3.48/results/tema4_energia_qoe/st_akiyo_h264.st" > results\tema4_energia_qoe\sim_com_sdn.log 2>&1
if errorlevel 1 (
    echo Fallback para sdn-5g-energy-qoe...
    docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=1 --nGnbs=10 --nUes=100 --bgRate=300kbps --simTime=16.0 --traceFile=/sim/ns-3.48/results/tema4_energia_qoe/st_akiyo_h264.st" > results\tema4_energia_qoe\sim_com_sdn.log 2>&1
)
type results\tema4_energia_qoe\sim_com_sdn.log

echo.
echo ==========================================================================
echo   Experimento concluido! Logs salvos em .\results\tema4_energia_qoe\
echo ==========================================================================
