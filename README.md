# 🌐 UNIFESSPA - Gerência de Redes de Computadores
## ⚡ Tema 4: Eficiência Energética de Antenas (gNBs) vs. Qualidade de Vídeo (QoE) em 5G Standalone com e sem SDN

Plataforma de simulação e experimentação em **5G NR Standalone (5G SA)** integrada a redes definidas por software (**SDN - OpenFlow 1.3**) e avaliação de qualidade de vídeo (**EvalVid - PSNR/MOS**), totalmente containerizada com **Docker**.

O projeto modela e compara o comportamento de uma rede 5G com **100 usuários simultâneos** sob o mecanismo de **Cell Sleep Mode** (desligamento inteligente de antenas para economia de energia segundo o modelo **EARTH**), avaliando o impacto na QoE do vídeo com roteamento tradicional vs. gerência programável com **SDN**.

---

## 🎯 Os Cenários de Avaliação Disponíveis

O projeto oferece flexibilidade total para executar as simulações em **dois formatos**:

```text
ns-3.48/scratch/
├── sdn-5g-energy-qoe.cc        # 🔄 Formato Unificado: alterna via flag --enableSdn=0 ou 1
├── sdn-5g-energy-baseline.cc   # 🔴 Formato Dedicado: Cenário 1 SEM SDN (Baseline Puro)
└── sdn-5g-energy-sdn.cc        # 🟢 Formato Dedicado: Cenário 2 COM SDN (OpenFlow 1.3 Puro)
```

---

### 🔴 Cenário 1: Sem SDN (Roteamento IP Convencional / Baseline)
* **Arquivos:** `sdn-5g-energy-baseline.cc` ou `sdn-5g-energy-qoe.cc --enableSdn=0`
* **Topologia:** **Estádio de Futebol com 10 gNBs** em anel elíptico interno ($a=80\text{ m}$, $b=58\text{ m}$, $z=25\text{ m}$, $3.5\text{ GHz}$, $100\text{ MHz}$, UMi LOS, `TxPower = 26.0 dBm`, Handover X2 ativo) e **100 UEs** nas arquibancadas ($a=135\text{ m}$, $b=95\text{ m}$), todos recebendo streaming de vídeo **EvalVid H.264** (`portas 4000..4099`).
* **Dinâmica de Energia:** **Sem controlador SDN, nenhuma antena é desligada** (`10/10` gNBs permanecem ativas durante toda a simulação, com `0` antenas em *Sleep Mode*).
* **Comportamento da Rede:** Backhaul único tradicional (`150 Mbps`, fila `2000p`), igualado em capacidade ao cenário Com SDN para comparação justa da gerência na rede de acesso e do *Sleep Mode*.

---

### 🟢 Cenário 2: Com SDN (OpenFlow 1.3 + Algoritmo de Exclusão com Critério MOS > 3.0)
* **Arquivos:** `sdn-5g-energy-sdn.cc` ou `sdn-5g-energy-qoe.cc --enableSdn=1`
* **Topologia:** Exatamente a mesma topologia física, posições de antenas/UEs, `TxPower = 26.0 dBm` e **100 UEs com vídeo EvalVid H.264** (`portas 4000..4099`) do Cenário 1 (`simTime = 16.0s`).
* **Gerência SDN & Algoritmo no Switch OpenFlow 1.3 (`OFSwitch13Controller`):**
  * **Modificação de Fluxos (`FlowMods`):** O controlador aplica regras OpenFlow 1.3 nos switches (`flow-mod`), desviando os 100 fluxos de vídeo (`UDP 4000..4099`) do enlace primário legado (`25 Mbps`) para a fatia dedicada de alta capacidade (`150 Mbps`, fila `2000p`).
  * **Critério de Exclusão (Usuários + MOS > 3.0):** A cada iteração, o controlador seleciona a gNB ativa com **menor número de usuários conectados**, aciona *Cell Sleep Mode* (rampa $5\text{ dBm} \to -50\text{ dBm}$ com Handover X2 forçado) e mede o **MOS pós-exclusão**. Se **`MOS <= 3.0`**, a antena é **imediatamente reativada e mantida ativa**; caso **`MOS > 3.0`**, a exclusão é confirmada.
  * **Telemetria Real:** Ambos os cenários registram `[TIMELINE]` a cada `0.5s` (usuários por antena `gNB0..gNB9`, energia EARTH, perda, atraso, PSNR, MOS), `[HANDOVER-EVENT]` (migrações `gNB origem → gNB destino`) e `[UE-FINAL]` (métricas individuais dos 100 UEs).

---

## ⚡ Como Funciona o Cálculo do Consumo de Energia?

O consumo energético é calculado dinamicamente a cada **$1.0\text{ segundo}$** de simulação através da função periódica `CalculateEnergyConsumption`, implementando o modelo padronizado **EARTH** (*Energy Aware Radio and Network Technologies*):

$$\text{Potência por gNB } (P_i) = \begin{cases} P_{\text{sleep}} = 39.0\text{ W}, & \text{se gNB em Sleep Mode} \\ P_0 + (\Delta_p \cdot P_{\text{max}} \cdot \rho_i) = 56.0 + (2.6 \cdot 6.3 \cdot \rho_i)\text{ W}, & \text{se gNB Ativa} \end{cases}$$

* $P_{\text{sleep}} = 39.0\text{ W}$: consumo em modo de sono profundo (amplificadores RF desligados);
* $P_0 = 56.0\text{ W}$: consumo base da antena ativa em vazio (sem tráfego);
* $P_{\text{max}} = 6.3\text{ W}$: potência de transmissão RF máxima UMi a $38\text{ dBm}$;
* $\Delta_p = 2.6$: fator de inclinação do consumo conforme o uso de recursos de rádio/PRBs ($\rho_i$);
* **Energia Total:** Integrada segundo a segundo: $\text{Energia (Joules)} += \sum P_i \times 1.0\text{ s}$.

---

## 📊 Síntese Comparativa dos Resultados (Estádio 10 gNBs / 100 UEs / `simTime = 16s`)

| Métrica Avaliada | 🔴 Sem SDN (Baseline) | 🟢 Com SDN (Proposta) | Limiar Mínimo Exigido | Status |
| :--- | :---: | :---: | :---: | :---: |
| **Conectividade RRC / Dados** | `100/100` UEs | `100/100` UEs | 100% | 🟢 100% Conectados |
| **Antenas Finais Ativas** | `10 / 10` (`0` em sono) | **`3 / 10` (`7` em sono)** | — | 🟢 Consolidado via SDN |
| **Economia de Energia (16s)** | `0.3%` (`8768.55 J` / `2.44 Wh`) | **`9.3%` (`815.42 J` poupados; `7977.70 J` / `2.22 Wh`)** | — | 🟢 Economia com SDN |
| **Regras OpenFlow (`FlowMods`)** | `0` | **`54` FlowMods** | — | 🟢 Controle Dinâmico |
| **Taxa de Perda de Pacotes** | `52.12%` (Crítico) | **`3.57%`** | — | 🟢 Reduzida com SDN |
| **Atraso Médio Fim-a-Fim** | `204.79 ms` | **`11.62 ms`** | $\le 50\text{ ms}$ | 🟢 Superado no SDN |
| **Jitter de Transmissão** | `28.31 ms` | **`3.16 ms`** | $\le 10\text{ ms}$ | 🟢 Superado no SDN |
| **PSNR Estimado** | `18.00 dB` (Degradado) | **`32.02 dB`** (Bom) | $\ge 30.0\text{ dB}$ | 🟢 Superado no SDN |
| **MOS (Escala ITU 1 a 5)** | **`1.00`** (Violada) | **`3.25`** (Aprovado) | $> 3.00$ | 🟢 Superado no SDN |

---

## 🚀 Passo a Passo Completo: Como Rodar as Simulações

Tudo roda dentro do container Docker oficial, garantindo que nada precise ser compilado ou instalado na sua máquina física.

### 📋 Pré-requisitos
1. **Docker Desktop** (Windows/macOS) ou **Docker Engine + Compose** (Linux).
2. Ter o Docker rodando no sistema.

---

### Passo 1: Clonar o Repositório e Conceder Permissões
No terminal Linux, WSL ou Git Bash:
```bash
git clone https://github.com/RikelmeBastosGomes00/5g-sdn-handover-evalvid.git
cd 5g-sdn-handover-evalvid

# Dar permissão de execução aos scripts:
chmod +x run_energy_qoe_experiment.sh run_pipeline.sh run_pbr_h264_experiment.sh

# Liberar permissão da pasta results (evita Permission Denied do Docker):
sudo chown -R $USER:$USER results/ && sudo chmod -R 777 results/
```

---

### Passo 2: Construir a Imagem Docker (Apenas no 1º uso)
```bash
docker compose build ns3-sim
# ou: make build
```
> ⏱️ *O primeiro build compila o ns-3.48, 5G-LENA, OFSwitch13 e EvalVid (leva de 10 a 15 minutos). Depois fica salvo em cache permanente.*

---

### Passo 3: Execução Comparativa Automática Completa (Recomendado)
Este comando executa automaticamente os dois cenários (Sem SDN e Com SDN), extrai as métricas de energia e qualidade, grava o CSV e gera todos os gráficos analíticos:

* **No Linux / WSL / macOS:**
  ```bash
  ./run_energy_qoe_experiment.sh
  # ou via Makefile:
  make energy
  ```

* **No Windows (Prompt CMD ou PowerShell):**
  ```cmd
  run_energy_qoe_experiment.bat
  ```

Os resultados serão salvos automaticamente em `./results/tema4_energia_qoe/` (varrendo por padrão os bitrates `192k`, `256k`, `384k`, `500k` e `1024k`; para rodar apenas um bitrate, use ex.: `BITRATES="500k" ./run_energy_qoe_experiment.sh`):
* `metricas_tema4.csv` e `metricas_bitrate_sweep.csv`: Tabelas consolidadas (`500k` e varredura completa) com Joules, Economia %, Vazão, Atraso, Jitter, Perdas, PSNR e MOS.
* `grafico_energia_vs_qoe.png` e `grafico_painel_completo_sbc.png`: Painéis em barras (2×2 e 2×3) comparando Energia, QoS e QoE.
* `grafico_qos_detalhado.png` e `grafico_qoe_detalhado.png`: Gráficos comparativos de barras de QoS e QoE.
* `grafico_variacao_bitrate.png` e `grafico_comparativo_migracao_bitrates.png`: Curvas multi-bitrate (`192k`–`1024k`) e impacto no MOS dos UEs migrados.
* **Séries temporais e análises reais** (geradas também por bitrate em `bitrates/<bitrate>/`):
  * `grafico_linhas_usuarios_por_antena.png` e `grafico_heatmap_usuarios_antenas.png`: Linha do tempo de UEs por antena (`gNB 0..9`) e mapa de calor Antena × Tempo.
  * `grafico_migracao_usuarios_antenas.png` e `grafico_mos_migracao_usuarios.png`: Handovers acumulados, matriz `gNB Origem → gNB Destino` e MOS dos UEs migrados vs. permanentes.
  * `grafico_correlacao_usuarios_qoe.png`: Painel multidimensional (Scatter UEs/antena × MOS × PSNR + Boxplot das 10 gNBs + Área empilhada).
  * `grafico_linhas_qoe_temporal.png`, `grafico_linhas_qos_temporal.png`, `grafico_linhas_energia_temporal.png` e `grafico_painel_temporal_completo.png`.
* `sim_sem_sdn_<bitrate>.log` e `sim_com_sdn_<bitrate>.log`: Logs detalhados com telemetria `[TIMELINE]`, `[HANDOVER-EVENT]` e `[UE-FINAL]`.

---

## 🛠️ Passo 4: Como Rodar Cada Cenário Separadamente

Você pode rodar qualquer um dos cenários de forma isolada para inspecionar os logs de energia, handover e pacotes em tempo real no terminal.

### 🎬 Preparação Prévia: Gerar o Vídeo H.264 (500 kbps, 600 frames / 20s)
Antes de rodar individualmente, garanta que o vídeo H.264 e seu trace de transmissão (`st_akiyo_h264.st`) estejam prontos. Execute este comando de 1 linha:
```bash
docker compose run --rm ns3-sim bash -c "ffmpeg -y -v panic -stream_loop 1 -i akiyo_cif.y4m -c:v libx264 -b:v 500k -bf 0 -g 30 -an akiyo_h264.mp4 && MP4Box -hint -mtu 1024 akiyo_h264.mp4 >/dev/null 2>&1 && mp4trace -f -s 10.1.1.2 4000 1024 akiyo_h264.mp4 > st_akiyo_h264.st"
```
*(Caso tenha acabado de atualizar os arquivos `.cc`, reconstrua a imagem `docker compose build ns3-sim` antes de rodar, ou compile em `ns3-dev` com `./ns3 build`).*

---

### Opção A: Executar via Cenário Unificado (`sdn-5g-energy-qoe`)
O arquivo `sdn-5g-energy-qoe.cc` permite alternar entre os modos utilizando o argumento `--enableSdn=0` ou `--enableSdn=1`:

#### 🔴 1. Rodar SEM SDN via `sdn-5g-energy-qoe`:
```bash
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=0 --nGnbs=10 --nUes=100 --bgRate=300kbps --simTime=16.0 --traceFile=st_akiyo_h264.st"
```

#### 🟢 2. Rodar COM SDN via `sdn-5g-energy-qoe`:
```bash
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=1 --nGnbs=10 --nUes=100 --bgRate=300kbps --simTime=16.0 --traceFile=st_akiyo_h264.st"
```

---

### Opção B: Executar via Cenários Dedicados Independentes
Se você preferir rodar os códigos C++ dedicados separados:

#### 🔴 1. Rodar o Cenário 1 (Sem SDN / Baseline):
```bash
docker compose run --rm ns3-sim ./ns3 run sdn-5g-energy-baseline
# ou via Makefile:
make baseline
```
*Com parâmetros customizados (ex: 100 usuários, 10 antenas e taxa de 300 kbps):*
```bash
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-baseline --nGnbs=10 --nUes=100 --bgRate=300kbps --simTime=16.0 --traceFile=st_akiyo_h264.st"
```

#### 🟢 2. Rodar o Cenário 2 (Com SDN / OpenFlow 1.3):
```bash
docker compose run --rm ns3-sim ./ns3 run sdn-5g-energy-sdn
# ou via Makefile:
make sdn
```
*Com parâmetros customizados:*
```bash
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-sdn --nGnbs=10 --nUes=100 --bgRate=300kbps --minMos=3.0 --simTime=16.0 --traceFile=st_akiyo_h264.st"
```

---

### 💻 Opção C: Modo Shell Interativo no Container (Depuração Manual)
Se preferir abrir um terminal interativo dentro do container para executar comandos ns-3 livremente:
```bash
make run
# ou: docker compose run --rm ns3-sim bash
```
Dentro do shell do container:
```bash
./ns3 run "sdn-5g-energy-qoe --enableSdn=0"
./ns3 run "sdn-5g-energy-qoe --enableSdn=1"
exit
```

---

### 📊 Como Regerar os Gráficos Analíticos
Após rodar os cenários, você pode regerar todos os gráficos a qualquer momento:
```bash
# Via Makefile:
make plots

# Ou diretamente no terminal Linux/WSL:
python3 plot_tema4_results.py
python3 plot_tema4_temporal_analysis.py
```

---

## ⚙️ Tabela Completa de Parâmetros de Linha de Comando

| Parâmetro | Padrão | Descrição |
| :--- | :---: | :--- |
| `--enableSdn=<0 ou 1>` | `1` | (`sdn-5g-energy-qoe`) Ativa (`1`) a gerência SDN OpenFlow 1.3 + algoritmo MOS ou desativa (`0`) mantendo 10/10 gNBs ativas |
| `--nGnbs=<quantidade>` | `10` | Número de antenas gNB no anel interno do estádio (padrão `10`) |
| `--nUes=<quantidade>` | `100` | Número total de UEs na rede (1 cliente móvel de vídeo + $N-1$ UEs concorrentes) |
| `--bgRate=<taxa>` | `300kbps` | Taxa de tráfego de fundo transmitida por cada UE concorrente (ex: `200kbps`, `300kbps`, `500kbps`) |
| `--minMos=<limiar>` | `3.0` | (`sdn` / `qoe`) Limiar mínimo de MOS pós-exclusão para manter a antena desligada (reativa se $\le 3.0$) |
| `--simTime=<segundos>` | `16.0` | Tempo total de duração da simulação em segundos |
| `--traceFile=<arquivo>` | `st_akiyo_h264.st` | Arquivo de rastreamento de envio de quadros de vídeo gerado pelo EvalVid |

---

## 🛠️ Comandos Rápidos do Makefile

| Comando | O que faz |
| :--- | :--- |
| `make energy` | Executa o experimento completo comparativo do Tema 4 (Sem SDN vs. Com SDN) |
| `make baseline` | Executa individualmente o Cenário 1 (Sem SDN / Baseline) |
| `make sdn` | Executa individualmente o Cenário 2 (Com SDN / OpenFlow 1.3) |
| `make plots` | Gera todos os gráficos analíticos (barras e séries temporais de linhas) |
| `make pipeline` | Roda o pipeline de vídeo EvalVid com codificação MPEG-4 e PSNR real |
| `make experiment` | Roda o experimento multi-UE com SDN Policy-Based Routing (PBR) |
| `make run` | Abre um terminal `bash` interativo dentro do container de simulação |
| `make dev` | Abre o container de desenvolvimento com código montado |
| `make clean` | Remove containers e imagens locais |

---

## 🎬 Outros Cenários Disponíveis no Repositório

### 1. `sdn-5g-handover-evalvid` (Pipeline de Transmissão Real de Vídeo)
Pipeline ponta a ponta: prepara o vídeo YUV/MP4 com FFmpeg e MP4Box, transmite via RTP sobre canal 5G móvel com handover e reconstrói o vídeo no receptor calculando PSNR e MOS quadro a quadro:
```bash
./run_pipeline.sh
```

### 2. `sdn-5g-handover-pbr-h264` (SDN Policy-Based Routing)
Avaliação de desvio de rota baseado em limiares de atraso e filas para múltiplos usuários com vídeo H.264:
```bash
./run_pbr_h264_experiment.sh
```

---

## ☁️ Execução na Nuvem com GitHub Actions & GHCR

O repositório possui workflows configurados em `.github/workflows/` para compilar e executar **todos os cenários em paralelo** diretamente nos servidores do GitHub (ideal para quem está em máquinas mais leves e não quer rodar Docker localmente):

### Pré-requisitos no Repositório GitHub (o que precisa para rodar)

1. **Habilitar GitHub Actions:** em `Settings → Actions → General`, manter selecionado **Allow all actions and reusable workflows**.
2. **Permissões do `GITHUB_TOKEN` (para o GHCR):** em `Settings → Actions → General → Workflow permissions`, selecionar **Read and write permissions** (necessário para que `build-image.yml` publique e atualize a imagem Docker no GitHub Container Registry).
3. **Acesso ao pacote no GHCR:** após a primeira execução do `build-image.yml`, a imagem `ghcr.io/<usuario>/<repositorio>:latest` fica disponível para o `simulation.yml` via `packages: read`.
4. **Permissão ao editar workflows via `git push` (opcional, apenas para desenvolvedores):** se alguém for alterar arquivos dentro de `.github/workflows/`, o Personal Access Token (PAT) usado no `git push` precisa ter os escopos **`repo`** e **`workflow`** marcados.

### Workflows Disponíveis

1. **Publicar / Atualizar Imagem Base no GHCR (`.github/workflows/build-image.yml` — *Build and Publish Docker Image*):**
   * Faz build e push da imagem runtime para `ghcr.io/<usuario>/<repositorio>:latest`.
   * Roda manualmente via **Actions → Run workflow** ou automaticamente em todo `push` na `main` que altere `Dockerfile`, `bofuss/**`, `ofsoftswitch13/**`, `ns-3.48/scratch/**`, `run_*.sh` ou `entrypoint.sh`.

2. **Executar Simulações em Paralelo (`.github/workflows/simulation.yml` — *Run 5G SDN Simulation*):**
   * **Estágio 1 — `build-docker`:** tenta puxar a imagem do GHCR como cache (`docker pull`), compila os cenários atuais (`--build-profile=release` para portabilidade entre CPUs x86_64) e compartilha a imagem entre os runners.
   * **Estágio 2 — Execução Paralela (simultânea):**
     * `sim-sem-sdn` (matriz `192k`, `256k`, `384k`, `500k`, `1024k`): gera o trace H.264 via `ffprobe` (`gen_trace.py`) e executa `sdn-5g-energy-baseline` (`16.0s`).
     * `sim-com-sdn` (matriz `192k`, `256k`, `384k`, `500k`, `1024k`): gera o trace H.264 via `ffprobe` (`gen_trace.py`) e executa `sdn-5g-energy-sdn` (`16.0s`).
     * `sim-pipeline`: executa `./run_pipeline.sh` (pipeline EvalVid completo).
     * `sim-pbr-h264`: executa `./run_pbr_h264_experiment.sh` (SDN PBR H.264).
   * **Estágio 3 — `gerar-graficos-tema4`:** baixa todos os logs de `sim-sem-sdn` e `sim-com-sdn`, consolida `metricas_tema4.csv` e `metricas_bitrate_sweep.csv`, gera todos os gráficos PNG (principais e por bitrate) e publica o pacote final.
   * **Gatilhos:**
     * **Automático:** a cada `push` na branch `main` (ignorando alterações apenas em `README.md` e `*.pdf`).
     * **Manual (`Actions → Run 5G SDN Simulation → Run workflow`):** permite escolher se deseja rodar também `sim-pipeline` e `sim-pbr-h264` em paralelo (`executar_pipeline_extra: true/false`, padrão `true`).
   * **Onde baixar os resultados:** ao concluir o workflow, abra a execução na aba **Actions** e role até **Artifacts** para baixar **`resultados-completos-estadio-run-<N>`** (CSVs, logs e gráficos PNG), além dos artifacts individuais (`results-sem-sdn`, `results-com-sdn`, `results-pipeline`, `results-pbr-h264`).

---

## 📁 Estrutura de Diretórios

```text
ns3-5g-sdn-video/
├── .github/workflows/
│   ├── build-image.yml                 # Build e publicação da imagem Docker no GHCR
│   └── simulation.yml                  # Pipeline paralelo (build -> 4 cenários -> gráficos)
├── Dockerfile                          # Receita multi-stage (deps -> bofuss -> ns3-build -> runtime)
├── docker-compose.yml                  # Definição dos containers ns3-sim e ns3-dev
├── Makefile                            # Atalhos rápidos (make energy, make baseline, make sdn, make plots)
├── run_energy_qoe_experiment.sh        # Execução automatizada completa do Tema 4 (Linux/WSL)
├── run_energy_qoe_experiment.bat       # Execução automatizada completa do Tema 4 (Windows)
├── plot_tema4_results.py               # Gráficos de barras comparativas (QoS, QoE e Energia)
├── plot_tema4_temporal_analysis.py     # Gráficos de séries temporais de linhas e curvas de sensibilidade
├── results/                            # Volume montado onde os resultados são salvos
└── ns-3.48/
    └── scratch/
        ├── sdn-5g-energy-qoe.cc        # Cenário unificado parametrizável (--enableSdn=0 ou 1)
        ├── sdn-5g-energy-baseline.cc   # Cenário dedicado 1: Sem SDN (Estádio 10 gNBs ativas, 100 UEs, 0 Sleep)
        ├── sdn-5g-energy-sdn.cc        # Cenário dedicado 2: Com SDN (Estádio 10 gNBs, 100 UEs, OpenFlow 1.3 + MOS > 3.0)
        ├── sdn-5g-handover-evalvid.cc  # Pipeline EvalVid
        └── sdn-5g-handover-pbr-h264.cc # Experimento PBR H.264
```

---

## 📜 Licença e Créditos

* **ns-3:** Licenciado sob a [GNU GPLv2](https://www.gnu.org/licenses/old-licenses/gpl-2.0.html).
* **5G-LENA:** Módulo NR SA desenvolvido pelo CTTC sob licença GPLv2.
* **OFSwitch13 & BOFUSS:** Datapath e switches OpenFlow 1.3 sob licença BSD/GPL.
* **EvalVid:** Desenvolvido pela Universidade Técnica de Berlim (TKN).
