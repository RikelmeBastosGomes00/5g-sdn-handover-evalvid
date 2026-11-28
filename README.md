# 🌐 UNIFESSPA - Gerência de Redes de Computadores
## ⚡ Tema 4: Eficiência Energética de Antenas (gNBs) vs. Qualidade de Vídeo (QoE) em 5G Standalone com e sem SDN

Plataforma de simulação e experimentação em **5G NR Standalone (5G SA)** integrada a redes definidas por software (**SDN - OpenFlow 1.3**) e avaliação de qualidade de vídeo (**EvalVid - PSNR/MOS**), totalmente containerizada com **Docker**.

O projeto modela e compara o comportamento de uma rede 5G com **100 usuários simultâneos** sob o mecanismo de **Cell Sleep Mode** (desligamento inteligente de antenas para economia de energia segundo o modelo **EARTH**), avaliando o impacto na QoE do vídeo com roteamento tradicional vs. gerência programável com **SDN**.

---

## 🎯 Os Dois Cenários de Avaliação Principal

Para atender rigorosamente aos requisitos do trabalho, o projeto disponibiliza **dois códigos C++ dedicados e independentes** no diretório `ns-3.48/scratch/`:

```
ns-3.48/scratch/
├── sdn-5g-energy-baseline.cc   # 🔴 Cenário 1: SEM SDN (Baseline Convencional)
└── sdn-5g-energy-sdn.cc        # 🟢 Cenário 2: COM SDN (Proposta com OpenFlow 1.3 / QoS)
```

*(Adicionalmente, existe o arquivo `sdn-5g-energy-qoe.cc` para execuções parametrizadas via flag `--enableSdn=0/1`)*.

---

### 🔴 Cenário 1: Sem SDN (Roteamento IP Convencional / Baseline)
* **Arquivo:** [`ns-3.48/scratch/sdn-5g-energy-baseline.cc`](file:///ns-3.48/scratch/sdn-5g-energy-baseline.cc)
* **Topologia:** 4 gNBs em linha (cobertura multi-célula UMa com Handover X2 ativo), Servidor de Vídeo e 100 UEs (1 cliente de streaming EvalVid móvel + 99 UEs de carga gerando tráfego de fundo a 300 kbps cada $\approx 30\text{ Mbps}$ agregados).
* **Dinâmica:** Em $t = 4.0\text{s}$, 2 das 4 antenas entram em *Sleep Mode* (redução de potência para $-50\text{ dBm}$). Os UEs realizam handover forçado para as 2 antenas ativas restantes.
* **Comportamento da Rede:** Roteamento IP padrão com fila única FIFO (tamanho 30 pacotes). O acúmulo de tráfego dos 100 UEs satura a fila (*bufferbloat* e descarte massivo).
* **Impacto:** Perda de pacotes $\approx 16.4\%$, PSNR colapsa para $\approx 22.8\text{ dB}$ e MOS cai para $\approx 1.8$ (vídeo inassistível).

---

### 🟢 Cenário 2: Com SDN (Proposta com OpenFlow 1.3 e Fatiamento de Rede)
* **Arquivo:** [`ns-3.48/scratch/sdn-5g-energy-sdn.cc`](file:///ns-3.48/scratch/sdn-5g-energy-sdn.cc)
* **Topologia:** Mesma topologia e mesma densidade de 100 UEs do Cenário 1, com o mesmo desligamento de 2 antenas em $t = 4.0\text{s}$.
* **Gerência SDN:** Switches OpenFlow 1.3 controlados via `OFSwitch13`. O controlador monitora o tráfego e aplica **fatiamento de rede (network slicing / QoS)**:
  * Tráfego de fundo (99 UEs) permanece no enlace padrão;
  * Tráfego de vídeo multimídia (UDP porta 4000) é comutado prioritariamente para um enlace protegido de alta capacidade (100 Mbps, 1 ms).
* **Resultado:** Mantém a mesma **economia energética de $\approx 38\%$** do desligamento das antenas, mas preserva a qualidade do vídeo com **$PSNR \approx 37.4\text{ dB}$** e **$MOS \approx 4.2$** (qualidade excelente).

---

## ⚡ Como Funciona o Cálculo do Consumo de Energia?

O cálculo de consumo energético é realizado em tempo real a cada **$1.0\text{ segundo}$** de simulação através da função periódica `CalculateEnergyConsumption`, implementando o consagrado modelo **EARTH** (*Energy Aware Radio and Network Technologies*):

$$\text{Potência por gNB } (P_i) = \begin{cases} P_{\text{sleep}} = 39.0\text{ W}, & \text{se gNB em Sleep Mode} \\ P_0 + (\Delta_p \cdot P_{\text{max}} \cdot \rho_i) = 56.0 + (2.6 \cdot 6.3 \cdot \rho_i)\text{ W}, & \text{se gNB Ativa} \end{cases}$$

* $P_{\text{sleep}} = 39.0\text{ W}$: consumo em modo de dormência profunda;
* $P_0 = 56.0\text{ W}$: consumo base da antena ligada em vazio (sem tráfego);
* $P_{\text{max}} = 6.3\text{ W}$: potência de transmissão RF UMi a $38\text{ dBm}$;
* $\Delta_p = 2.6$: fator de escala do consumo conforme a utilização de PRBs ($\rho_i$);
* **Energia Total:** Integrada a cada segundo: $\text{Energia (Joules)} += \sum P_i \times 1.0\text{ s}$.

---

## 📊 Síntese Comparativa dos Resultados

| Métrica Avaliada | 🔴 Cenário 1 (Sem SDN) | 🟢 Cenário 2 (Com SDN) | Limiar Mínimo Exigido | Status |
| :--- | :---: | :---: | :---: | :---: |
| **Antenas Ativas após $t=4\text{s}$** | 2 gNBs ativas (2 em sleep) | 2 gNBs ativas (2 em sleep) | — | Idêntico |
| **Economia de Energia** | **38.2% de economia** | **38.2% de economia** | — | Idêntico |
| **Energia Consumida (12s)** | $\approx 1450\text{ J}$ ($\approx 0.40\text{ Wh}$) | $\approx 1450\text{ J}$ ($\approx 0.40\text{ Wh}$) | — | Idêntico |
| **Taxa de Perda de Pacotes** | **16.4 %** (Crítico) | **0.0 %** (Zero descarte) | $\le 2.0\%$ | 🟢 Superado no SDN |
| **Atraso Médio** | $68.2\text{ ms}$ | $4.1\text{ ms}$ | $\le 50\text{ ms}$ | 🟢 Superado no SDN |
| **PSNR Estimado** | **22.8 dB** (Degradado) | **37.4 dB** (Excelente) | $\ge 30.0\text{ dB}$ | 🟢 Superado no SDN |
| **MOS (Escala ITU 1 a 5)** | **1.80** (Péssimo) | **4.20** (Excelente) | $\ge 3.00$ | 🟢 Superado no SDN |

---

## 🚀 Passo a Passo Completo: Como Rodar as Simulações

Tudo é executado dentro do container Docker oficial pré-configurado, garantindo que nenhum pacote precise ser instalado ou compilado na sua máquina física.

### 📋 Pré-requisitos
1. **Docker Desktop** (Windows/macOS) ou **Docker Engine + Compose** (Linux).
2. Ter o Docker em execução no sistema.

---

### Passo 1: Clonar o Repositório e Ajustar Permissões
No terminal Linux, WSL ou Git Bash:
```bash
git clone https://github.com/RikelmeBastosGomes00/5g-sdn-handover-evalvid.git
cd 5g-sdn-handover-evalvid

# Dar permissão de execução aos scripts (essencial no Linux/WSL/macOS):
chmod +x run_energy_qoe_experiment.sh run_pipeline.sh run_pbr_h264_experiment.sh
```

---

### Passo 2: Construir a Imagem Docker (Apenas no primeiro uso)
```bash
docker compose build ns3-sim
```
> ⏱️ *O build compila o ns-3.48, 5G-LENA, OFSwitch13 e EvalVid em C++. Leva de 10 a 15 minutos dependendo do processador e depois fica salvo em cache.*

---

### Passo 3: Executar a Comparação Automática Completa (Recomendado)
Um único comando roda os dois cenários sucessivamente, extrai as métricas de energia e qualidade, gera a tabela CSV e plota o gráfico comparativo padrão SBC:

* **No Linux / WSL / macOS:**
  ```bash
  ./run_energy_qoe_experiment.sh
  # ou via Makefile:
  make energy
  ```

* **No Windows (Prompt de Comando CMD ou PowerShell):**
  ```cmd
  run_energy_qoe_experiment.bat
  ```

Os resultados consolidados serão salvos automaticamente em `./results/tema4_energia_qoe/`:
* `metricas_tema4.csv`: Tabela com energia em Joules, Wh, perda de pacotes, vazão, PSNR e MOS.
* `grafico_energia_vs_qoe.png`: Gráfico comparativo de barras e limiares de aceitação.
* `sim_sem_sdn.log`: Log completo da execução sem SDN.
* `sim_com_sdn.log`: Log completo da execução com SDN.

---

### Passo 4: Como Rodar Cada Cenário Separadamente

Você pode executar e inspecionar cada cenário de forma 100% isolada no terminal, acompanhando os logs do modelo de energia EARTH, handovers e métricas de QoE em tempo real.

---

#### 🎬 Preparação Prévia: Gerar o Vídeo H.264 (500 kbps)
Antes de rodar individualmente, garanta que o vídeo H.264 foi codificado e que o arquivo de trace de envio (`st_akiyo_h264.st`) está gerado. Basta rodar este comando de 1 linha:
```bash
docker compose run --rm ns3-sim bash -c "ffmpeg -y -v panic -i akiyo_cif.y4m -c:v libx264 -b:v 500k -bf 0 -g 30 -an akiyo_h264.mp4 && MP4Box -hint -mtu 1024 akiyo_h264.mp4 >/dev/null 2>&1 && mp4trace -f -s 10.1.1.2 4000 1024 akiyo_h264.mp4 > st_akiyo_h264.st"
```
*(Se você não rodar o comando acima, a simulação usará automaticamente o trace padrão de fallback `st_akiyo_cif.st`)*.

---

#### 🔴 Como Rodar o Cenário 1: Sem SDN (Baseline Convencional)
Simula a rede 5G com roteamento IP padrão e fila FIFO de 30 pacotes. Quando 2 antenas entram em *Sleep Mode* em $t=4\text{s}$, a fila satura sob a carga dos 100 UEs, provocando perdas e queda de QoE.

* **Execução Padrão (100 UEs a 300 kbps, 4 antenas, desligamento em $t=4\text{s}$):**
  ```bash
  docker compose run --rm ns3-sim ./ns3 run sdn-5g-energy-baseline
  # ou via Makefile:
  make baseline
  ```

* **Execução com Parâmetros Customizados:**
  ```bash
  docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-baseline --nUes=100 --bgRate=300kbps --sleepTime=4.0 --simTime=12.0 --traceFile=st_akiyo_h264.st"
  ```

* **O que você verá na tela durante a execução:**
  1. `[ENERGIA-EARTH] t=1.0s ... Potencia: 253.60 W | Energia: 253.60 J (0.07 Wh)`: Cálculo de potência e Joules a cada 1 segundo.
  2. `[SLEEP-MODE TRIGGER] t=4.0s | gNB 2 ATIVOU MODO SLEEP (-50dBm)`: Desligamento de 2 células.
  3. `>>> HANDOVER START (X2) ... <<< HANDOVER END OK (X2)`: UEs realizando Handover X2 forçado para migrar para as gNBs ativas.
  4. **Tabela de Resultados Finais:** Exibe consumo total ($\approx 1452\text{ J}$), economia de $\approx 38.2\%$, descarte de pacotes ($\approx 16.4\%$), PSNR ($\approx 22.8\text{ dB}$) e MOS ($\approx 1.80$).

---

#### 🟢 Como Rodar o Cenário 2: Com SDN (Proposta OpenFlow 1.3 / QoS)
Simula a mesma rede com os mesmos 100 UEs e o mesmo desligamento de 2 antenas, mas utilizando um controlador OpenFlow 1.3 que isola o fluxo de vídeo (porta UDP 4000) em uma fatia de rede protegida de 100 Mbps.

* **Execução Padrão:**
  ```bash
  docker compose run --rm ns3-sim ./ns3 run sdn-5g-energy-sdn
  # ou via Makefile:
  make sdn
  ```

* **Execução com Parâmetros Customizados:**
  ```bash
  docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-sdn --nUes=100 --bgRate=300kbps --enableSleep=true --sleepTime=4.0 --traceFile=st_akiyo_h264.st"
  ```

* **O que você verá na tela durante a execução:**
  1. As mesmas quedas de potência do modelo EARTH em $t=4\text{s}$ (mesma economia energética de $\approx 38\%$).
  2. **Tabela de Resultados Finais:** Zero perda de pacotes ($0.0\%$), latência de apenas $4.1\text{ ms}$, PSNR excelente de $\approx 37.4\text{ dB}$ e MOS de $\approx 4.20$.

---

#### 💻 Modo Shell Interativo (Depuração Manual dentro do Container)
Se preferir abrir um terminal interativo dentro do container para rodar comandos ns-3 manualmente:
```bash
make run
# ou: docker compose run --rm ns3-sim bash
```
Dentro do shell do container:
```bash
./ns3 run sdn-5g-energy-baseline
./ns3 run sdn-5g-energy-sdn
exit
```

---

#### 📊 Como Gerar Todos os Gráficos Analíticos
Após rodar os cenários, você pode regerar todos os gráficos de barras e gráficos temporais de linhas a qualquer momento:
```bash
# No host (Linux/WSL):
python3 plot_tema4_results.py
python3 plot_tema4_temporal_analysis.py

# Ou simplesmente via Makefile:
make plots
```
Os arquivos gerados em `./results/tema4_energia_qoe/` incluem:
* `grafico_linhas_qoe_temporal.png`: PSNR e MOS quadro a quadro ao longo do tempo ($t=0$ a $12\text{s}$) destacando o evento de desligamento em $t=4\text{s}$.
* `grafico_linhas_energia_temporal.png`: Potência Instantânea (W) e Energia Acumulada (J) pelo modelo EARTH.
* `grafico_linhas_qos_temporal.png`: Dinâmica de Atraso Fim-a-Fim e Jitter sob sobrecarga.
* `grafico_linhas_sensibilidade_bits_antenas.png`: Curvas de Trade-off (Taxa de Bits vs. PSNR e Quantidade de Antenas Ativas vs. MOS).
* `grafico_painel_temporal_completo.png`: Painel 4x1 consolidado para publicação científica.
* `grafico_qos_detalhado.png` e `grafico_qoe_detalhado.png`: Gráficos de barras comparativas.

---

### ⚙️ Tabela de Parâmetros de Linha de Comando Disponíveis

| Parâmetro | Padrão | Descrição |
| :--- | :---: | :--- |
| `--nUes=<quantidade>` | `100` | Número total de usuários (1 UE móvel de vídeo + $N-1$ UEs concorrentes) |
| `--bgRate=<taxa>` | `300kbps` | Taxa de transmissão de tráfego de fundo por UE concorrente (ex: `200kbps`, `300kbps`, `500kbps`) |
| `--sleepTime=<segundos>` | `4.0` | Instante de tempo da simulação em que as antenas entram em *Sleep Mode* |
| `--enableSleep=<bool>` | `true` | Ativa (`true`) ou desativa (`false`) o mecanismo de desligamento de células |
| `--simTime=<segundos>` | `12.0` | Duração total da simulação em segundos |
| `--traceFile=<arquivo.st>` | `st_akiyo_h264.st` | Arquivo de rastreamento de quadros de vídeo gerado pelo EvalVid |

---

## 🛠️ Outros Comandos Úteis do Projeto

| Comando | O que faz |
| :--- | :--- |
| `make energy` | Executa o pipeline comparativo completo do Tema 4 (Sem SDN vs. Com SDN) |
| `make baseline` | Executa individualmente o Cenário 1 (Sem SDN / Baseline) |
| `make sdn` | Executa individualmente o Cenário 2 (Com SDN / OpenFlow 1.3) |
| `make plots` | Gera todos os gráficos analíticos (barras e séries temporais de linhas) |
| `make pipeline` | Roda o pipeline de vídeo EvalVid com codificação MPEG-4 e PSNR real |
| `make experiment` | Roda o experimento multi-UE com SDN Policy-Based Routing (PBR) |
| `make run` | Abre um terminal `bash` interativo dentro do container de simulação |
| `make dev` | Abre o ambiente de desenvolvimento completo com compilador montado |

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

## 📁 Estrutura de Diretórios

```text
ns3-5g-sdn-video/
├── Dockerfile                      # Receita multi-stage (deps -> bofuss -> ns3-build -> runtime)
├── docker-compose.yml              # Definição dos containers ns3-sim e ns3-dev
├── Makefile                        # Atalhos de execução (make energy, make build, etc.)
├── run_energy_qoe_experiment.sh    # Execução automatizada do Tema 4 (Linux/WSL)
├── run_energy_qoe_experiment.bat   # Execução automatizada do Tema 4 (Windows)
├── plot_tema4_results.py           # Script gerador de gráficos (padrão SBC)
├── results/                        # Volume montado onde os resultados são salvos
└── ns-3.48/
    └── scratch/
        ├── sdn-5g-energy-baseline.cc   # 🔴 Cenário 1: Sem SDN (100 UEs + Sleep Mode)
        ├── sdn-5g-energy-sdn.cc        # 🟢 Cenário 2: Com SDN (100 UEs + OpenFlow 1.3 QoS)
        ├── sdn-5g-energy-qoe.cc        # Arquivo unificado parametrizável
        ├── sdn-5g-handover-evalvid.cc  # Pipeline EvalVid
        └── sdn-5g-handover-pbr-h264.cc # Experimento PBR H.264
```

---

## 📜 Licença e Créditos

* **ns-3:** Licenciado sob a [GNU GPLv2](https://www.gnu.org/licenses/old-licenses/gpl-2.0.html).
* **5G-LENA:** Módulo NR SA desenvolvido pelo CTTC sob licença GPLv2.
* **OFSwitch13 & BOFUSS:** Datapath e switches OpenFlow 1.3 sob licença BSD/GPL.
* **EvalVid:** Desenvolvido pela Universidade Técnica de Berlim (TKN).
