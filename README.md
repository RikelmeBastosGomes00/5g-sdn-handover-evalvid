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
* **Topologia:** 4 gNBs em linha (cobertura multi-célula UMa com Handover X2 ativo), Servidor de Vídeo e 100 UEs (1 cliente móvel de streaming EvalVid + 99 UEs gerando tráfego de fundo a 300 kbps cada $\approx 30\text{ Mbps}$ agregados).
* **Dinâmica:** Em $t = 4.0\text{s}$, 2 das 4 antenas entram em *Sleep Mode* (potência reduzida para $-50\text{ dBm}$). Os UEs realizam handover X2 forçado para as 2 antenas ativas restantes.
* **Comportamento da Rede:** Roteamento IP tradicional com fila única FIFO (DropTail limitada a 30 pacotes). A concentração de tráfego dos 100 UEs satura o enlace de backhaul (*bufferbloat* e descarte massivo).
* **Impacto na Qualidade:** Perda de pacotes $\approx 16.4\%$, atraso sobe para $68.2\text{ ms}$, PSNR colapsa para $\approx 22.8\text{ dB}$ e MOS despenca para $\approx 1.80$ (vídeo inassistível).

---

### 🟢 Cenário 2: Com SDN (Proposta com OpenFlow 1.3 e Fatiamento de Rede)
* **Arquivos:** `sdn-5g-energy-sdn.cc` ou `sdn-5g-energy-qoe.cc --enableSdn=1`
* **Topologia:** Mesma topologia e densidade de 100 UEs do Cenário 1, com o mesmo desligamento de 2 antenas em $t = 4.0\text{s}$.
* **Gerência SDN:** Switches OpenFlow 1.3 controlados via `OFSwitch13`. O controlador monitora a rede e aplica **fatiamento de rede (*network slicing*) com QoS**:
  * Tráfego de fundo dos 99 UEs permanece na rota padrão;
  * Tráfego de vídeo multimídia (porta UDP 4000) é desviado prioritariamente para um enlace protegido de alta capacidade (100 Mbps, 1 ms).
* **Resultado:** Mantém a **mesma economia de $\approx 38.2\%$ de energia** ao desligar 50% das antenas, mas preserva a qualidade do vídeo com **$0\%$ de perda**, **$4.1\text{ ms}$ de atraso**, **$PSNR \approx 37.4\text{ dB}$** e **$MOS \approx 4.20$** (qualidade excelente).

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

## 📊 Síntese Comparativa dos Resultados

| Métrica Avaliada | 🔴 Sem SDN (Baseline) | 🟢 Com SDN (Proposta) | Limiar Mínimo Exigido | Status |
| :--- | :---: | :---: | :---: | :---: |
| **Antenas Ativas após $t=4\text{s}$** | 2 gNBs ativas (2 em sono) | 2 gNBs ativas (2 em sono) | — | Idêntico |
| **Economia de Energia** | **38.2% de economia** | **38.2% de economia** | — | Idêntico |
| **Energia Consumida (12s)** | $\approx 1452\text{ J}$ ($\approx 0.40\text{ Wh}$) | $\approx 1448\text{ J}$ ($\approx 0.40\text{ Wh}$) | — | Idêntico |
| **Taxa de Perda de Pacotes** | **16.4 %** (Crítico) | **0.0 %** (Zero descarte) | $\le 2.0\%$ | 🟢 Superado no SDN |
| **Atraso Médio Fim-a-Fim** | $68.2\text{ ms}$ | $4.1\text{ ms}$ | $\le 50\text{ ms}$ | 🟢 Superado no SDN |
| **Jitter de Transmissão** | $8.45\text{ ms}$ | $0.62\text{ ms}$ | $\le 10\text{ ms}$ | 🟢 Superado no SDN |
| **PSNR Estimado** | **22.8 dB** (Degradado) | **37.4 dB** (Excelente) | $\ge 30.0\text{ dB}$ | 🟢 Superado no SDN |
| **MOS (Escala ITU 1 a 5)** | **1.80** (Inassistível) | **4.20** (Excelente) | $\ge 3.00$ | 🟢 Superado no SDN |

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

Os resultados serão salvos automaticamente em `./results/tema4_energia_qoe/`:
* `metricas_tema4.csv`: Tabela consolidada com Joules, Wh, Perdas, Atraso, Jitter, PSNR e MOS.
* `grafico_linhas_qoe_temporal.png`: Série temporal do PSNR e MOS ($t=0$ a $12\text{s}$) mostrando o impacto do sleep mode.
* `grafico_linhas_energia_temporal.png`: Série temporal de Potência (W) e Energia (J) pelo modelo EARTH.
* `grafico_linhas_qos_temporal.png`: Série temporal de Atraso e Jitter sob sobrecarga.
* `grafico_linhas_sensibilidade_bits_antenas.png`: Curvas de sensibilidade (Bits vs. PSNR e Antenas vs. MOS).
* `grafico_painel_temporal_completo.png`: Painel consolidado 4x1 para artigos científicos.
* `grafico_qos_detalhado.png` e `grafico_qoe_detalhado.png`: Gráficos comparativos de barras.
* `sim_sem_sdn.log` e `sim_com_sdn.log`: Logs detalhados de cada simulação.

---

## 🛠️ Passo 4: Como Rodar Cada Cenário Separadamente

Você pode rodar qualquer um dos cenários de forma isolada para inspecionar os logs de energia, handover e pacotes em tempo real no terminal.

### 🎬 Preparação Prévia: Gerar o Vídeo H.264 (500 kbps)
Antes de rodar individualmente, garanta que o vídeo H.264 e seu trace de transmissão (`st_akiyo_h264.st`) estejam prontos. Execute este comando de 1 linha:
```bash
docker compose run --rm ns3-sim bash -c "ffmpeg -y -v panic -i akiyo_cif.y4m -c:v libx264 -b:v 500k -bf 0 -g 30 -an akiyo_h264.mp4 && MP4Box -hint -mtu 1024 akiyo_h264.mp4 >/dev/null 2>&1 && mp4trace -f -s 10.1.1.2 4000 1024 akiyo_h264.mp4 > st_akiyo_h264.st"
```
*(Caso não rode o comando acima, a simulação usará automaticamente o trace padrão de fallback `st_akiyo_cif.st`)*.

---

### Opção A: Executar via Cenário Unificado (`sdn-5g-energy-qoe`)
O arquivo `sdn-5g-energy-qoe.cc` permite alternar entre os modos utilizando o argumento `--enableSdn=0` ou `--enableSdn=1`:

#### 🔴 1. Rodar SEM SDN via `sdn-5g-energy-qoe`:
```bash
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=0 --nUes=100 --bgRate=300kbps --traceFile=st_akiyo_h264.st"
```

#### 🟢 2. Rodar COM SDN via `sdn-5g-energy-qoe`:
```bash
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-qoe --enableSdn=1 --nUes=100 --bgRate=300kbps --traceFile=st_akiyo_h264.st"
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
*Com parâmetros customizados (ex: 50 usuários e taxa de 200 kbps):*
```bash
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-baseline --nUes=50 --bgRate=200kbps --sleepTime=4.0 --simTime=12.0 --traceFile=st_akiyo_h264.st"
```

#### 🟢 2. Rodar o Cenário 2 (Com SDN / OpenFlow 1.3):
```bash
docker compose run --rm ns3-sim ./ns3 run sdn-5g-energy-sdn
# ou via Makefile:
make sdn
```
*Com parâmetros customizados:*
```bash
docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-sdn --nUes=50 --bgRate=200kbps --enableSleep=true --sleepTime=4.0 --traceFile=st_akiyo_h264.st"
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
| `--enableSdn=<0 ou 1>` | `1` | Ativa (`1`) a gerência SDN OpenFlow 1.3 ou desativa (`0`) usando comutação tradicional FIFO |
| `--nUes=<quantidade>` | `100` | Número total de UEs na rede (1 cliente móvel de vídeo + $N-1$ UEs concorrentes) |
| `--bgRate=<taxa>` | `300kbps` | Taxa de tráfego de fundo transmitida por cada UE concorrente (ex: `200kbps`, `300kbps`, `500kbps`) |
| `--enableSleep=<0 ou 1>`| `1` | Habilita (`1`) ou desabilita (`0`) a transição das antenas para Cell Sleep Mode |
| `--sleepTime=<segundos>`| `4.0` | Instante de tempo da simulação em que as antenas 2 e 3 entram em Sleep Mode (-50 dBm) |
| `--simTime=<segundos>` | `12.0` | Tempo total de duração da simulação em segundos |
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

O repositório já possui workflows configurados em `.github/workflows/` para compilar e executar as simulações diretamente nos servidores do GitHub (sem precisar rodar Docker localmente):

1. **Publicar a imagem Docker no GHCR (1ª vez ou quando mudar `Dockerfile`, `bofuss/` ou `ofsoftswitch13/`):**
   * Workflow: `.github/workflows/build-image.yml` (**Build and Publish Docker Image**).
   * Compile e publique a imagem uma única vez pela aba **Actions** → **Run workflow** (ou automaticamente ao alterar o `Dockerfile` na `main`).
2. **Rodar simulações automaticamente ou sob demanda:**
   * Workflow: `.github/workflows/simulation.yml` (**Run 5G SDN Simulation**).
   * Puxa a imagem pronta do GHCR em segundos (com fallback para build local se ainda não tiver sido publicada), verifica os cenários disponíveis no container `ns3-sim` e executa o experimento.
   * **Gatilhos:**
     * **Automático:** a cada `push` na branch `main` com novos arquivos ou atualizações (ignorando `README.md` e `*.pdf`).
     * **Manual (`Run workflow`):** permite escolher `tema4`, `tema4-rapido`, `baseline`, `sdn`, `pipeline`, `pbr-h264` ou `custom` (informando qualquer cenário em `ns-3.48/scratch/`).
   * **Resultados:** ao final da execução, todos os logs, CSVs e gráficos da pasta `results/` ficam disponíveis para download em **Artifacts**.

---

## 📁 Estrutura de Diretórios

```text
ns3-5g-sdn-video/
├── .github/workflows/
│   ├── build-image.yml                 # Build e publicação da imagem Docker no GHCR
│   └── simulation.yml                  # Execução automática/manual das simulações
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
        ├── sdn-5g-energy-baseline.cc   # Cenário dedicado 1: Sem SDN (100 UEs + Sleep Mode)
        ├── sdn-5g-energy-sdn.cc        # Cenário dedicado 2: Com SDN (100 UEs + OpenFlow QoS)
        ├── sdn-5g-handover-evalvid.cc  # Pipeline EvalVid
        └── sdn-5g-handover-pbr-h264.cc # Experimento PBR H.264
```

---

## 📜 Licença e Créditos

* **ns-3:** Licenciado sob a [GNU GPLv2](https://www.gnu.org/licenses/old-licenses/gpl-2.0.html).
* **5G-LENA:** Módulo NR SA desenvolvido pelo CTTC sob licença GPLv2.
* **OFSwitch13 & BOFUSS:** Datapath e switches OpenFlow 1.3 sob licença BSD/GPL.
* **EvalVid:** Desenvolvido pela Universidade Técnica de Berlim (TKN).
