/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/**
 * UNIFESSPA - Disciplina: Gerência de Redes de Computadores
 * Tema 4: Eficiência Energética das gNBs (Cell Sleep Mode) vs. Qualidade de Vídeo (QoE)
 *
 * CENÁRIO 2: PROPOSTA COM GERÊNCIA SDN (OpenFlow 1.3 + Algoritmo de Exclusão Dinâmica)
 * - 10 gNBs multi-célula (UMa, grade 2x5) com X2 Handover ativo.
 * - 100 Usuários Móveis (1 fluxo de vídeo EvalVid H.264 prioritário + 99 UEs de carga a 300 kbps).
 * - Backhaul SDN OpenFlow 1.3 (OFSwitch13 / BOFUSS) com controlador programável (EnergySdnController).
 * - Algoritmo SDN nos Switches OpenFlow:
 *   1. Verifica conectividade RRC/IP dos 100 UEs e distribui/monitora usuários por gNB.
 *   2. Seleciona a antena ativa candidata com MENOR quantidade de usuários conectados.
 *   3. Modifica dinamicamente as regras de fluxo OpenFlow 1.3 nos switches (DpctlExecute)
 *      para isolar o fluxo de vídeo (UDP 4000) na fatia protegida de 100 Mbps e gerenciar o backhaul.
 *   4. Coloca a gNB candidata em Cell Sleep Mode (-50 dBm -> Handover X2 dos UEs).
 *   5. Mede o MOS pós-exclusão na janela de observação:
 *      - Se MOS > 3.0 e UEs conectados: confirma exclusão da antena (economia EARTH).
 *      - Se MOS <= 3.0: reativa e MANTÉM a antena ativa (critério de qualidade QoE preservado).
 * - Modelo EARTH: P_sleep = 39 W, P_0 = 56 W, P_max = 6.3 W, delta_p = 2.6.
 */

// 1. OFSwitch13 deve vir antes da STL para evitar colisão de struct list no C++23
#include "ns3/ofswitch13-module.h"

#include "ns3/antenna-module.h"
#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/csma-module.h"
#include "ns3/evalvid-client-server-helper.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/internet-module.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"
#include "ns3/nr-module.h"
#include "ns3/point-to-point-module.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("Sdn5gEnergySdn");

// ============================================================================
// Controlador SDN OpenFlow 1.3 Programável (OFSwitch13Controller)
// ============================================================================
class EnergySdnController : public OFSwitch13Controller
{
  public:
    EnergySdnController()
        : m_sw0DpId(0),
          m_sw1DpId(0),
          m_sw0PgwPort(1),
          m_sw0PrimPort(2),
          m_sw0AltPort(3),
          m_sw1PrimPort(1),
          m_sw1AltPort(2),
          m_sw1HostPort(3),
          m_videoPort(4000),
          m_videoSliceActive(false),
          m_flowModCount(0)
    {
    }

    ~EnergySdnController() override = default;

    static TypeId GetTypeId()
    {
        static TypeId tid = TypeId("ns3::EnergySdnController")
                                .SetParent<OFSwitch13Controller>()
                                .SetGroupName("OFSwitch13")
                                .AddConstructor<EnergySdnController>();
        return tid;
    }

    void ConfigureTopologyIds(uint64_t sw0DpId, uint64_t sw1DpId, uint16_t videoPort)
    {
        m_sw0DpId = sw0DpId;
        m_sw1DpId = sw1DpId;
        m_videoPort = videoPort;
    }

    // Modifica dinamicamente as regras OpenFlow 1.3 nos switches para priorizar vídeo na fatia de 100 Mbps
    void ActivateVideoQoSSlice(const std::string& reason)
    {
        if (m_sw0DpId == 0 || m_sw1DpId == 0)
        {
            return;
        }

        std::ostringstream cmdSw1Dl;
        cmdSw1Dl << "flow-mod cmd=add,table=0,prio=600 "
                 << "in_port=" << m_sw1HostPort
                 << ",eth_type=0x0800,ip_proto=17,udp_src=" << m_videoPort
                 << " apply:output=" << m_sw1AltPort;
        DpctlExecute(m_sw1DpId, cmdSw1Dl.str());

        std::ostringstream cmdSw1Ul;
        cmdSw1Ul << "flow-mod cmd=add,table=0,prio=600 "
                 << "in_port=" << m_sw1HostPort
                 << ",eth_type=0x0800,ip_proto=17,udp_dst=" << m_videoPort
                 << " apply:output=" << m_sw1AltPort;
        DpctlExecute(m_sw1DpId, cmdSw1Ul.str());

        std::ostringstream cmdSw0Ul;
        cmdSw0Ul << "flow-mod cmd=add,table=0,prio=600 "
                 << "in_port=" << m_sw0PgwPort
                 << ",eth_type=0x0800,ip_proto=17,udp_dst=" << m_videoPort
                 << " apply:output=" << m_sw0AltPort;
        DpctlExecute(m_sw0DpId, cmdSw0Ul.str());

        std::ostringstream cmdSw0Dl;
        cmdSw0Dl << "flow-mod cmd=add,table=0,prio=600 "
                 << "in_port=" << m_sw0PgwPort
                 << ",eth_type=0x0800,ip_proto=17,udp_src=" << m_videoPort
                 << " apply:output=" << m_sw0AltPort;
        DpctlExecute(m_sw0DpId, cmdSw0Dl.str());

        m_flowModCount += 4;
        m_videoSliceActive = true;
        std::cout << "[SDN-SWITCH t=" << std::fixed << std::setprecision(2)
                  << Simulator::Now().GetSeconds() << "s] Flow-Mod OpenFlow 1.3 aplicado ("
                  << reason << ") | Video UDP:" << m_videoPort
                  << " -> Fatia 100Mbps | Total FlowMods: " << m_flowModCount << std::endl;
    }

    // Rebalanca ou restaura fluxo de fundo nos switches conforme estado das antenas
    void UpdateBackhaulFlowPolicy(bool useAltForAllTraffic, const std::string& reason)
    {
        if (m_sw0DpId == 0 || m_sw1DpId == 0)
        {
            return;
        }

        uint32_t sw0Out = useAltForAllTraffic ? m_sw0AltPort : m_sw0PrimPort;
        uint32_t sw1Out = useAltForAllTraffic ? m_sw1AltPort : m_sw1PrimPort;

        std::ostringstream c1, c2;
        c1 << "flow-mod cmd=add,table=0,prio=200 in_port=" << m_sw0PgwPort
           << ",eth_type=0x0800 apply:output=" << sw0Out;
        c2 << "flow-mod cmd=add,table=0,prio=200 in_port=" << m_sw1HostPort
           << ",eth_type=0x0800 apply:output=" << sw1Out;
        DpctlExecute(m_sw0DpId, c1.str());
        DpctlExecute(m_sw1DpId, c2.str());
        m_flowModCount += 2;

        std::cout << "[SDN-SWITCH t=" << std::fixed << std::setprecision(2)
                  << Simulator::Now().GetSeconds() << "s] Politica de Fluxo Atualizada ("
                  << reason << ") | Rota Fundo: "
                  << (useAltForAllTraffic ? "Fatia Alta Capacidade (100Mbps)" : "Enlace Primario (25Mbps)")
                  << " | FlowMods: " << m_flowModCount << std::endl;
    }

    uint32_t GetFlowModCount() const
    {
        return m_flowModCount;
    }

  protected:
    void HandshakeSuccessful(Ptr<const RemoteSwitch> swtch) override
    {
        uint64_t dpId = swtch->GetDpId();
        DpctlExecute(dpId, "set-config miss=128");

        if (dpId == m_sw0DpId)
        {
            // Switch 0 (PGW <-> Enlaces): por padrao ARP e IPv4 seguem pelo enlace primario (sem loop)
            DpctlExecute(dpId, "flow-mod cmd=add,table=0,prio=100 in_port=1 apply:output=2");
            DpctlExecute(dpId, "flow-mod cmd=add,table=0,prio=100 in_port=2 apply:output=1");
            DpctlExecute(dpId, "flow-mod cmd=add,table=0,prio=100 in_port=3 apply:output=1");
            m_flowModCount += 3;
        }
        else if (dpId == m_sw1DpId)
        {
            // Switch 1 (Enlaces <-> RemoteHost): sem loop L2
            DpctlExecute(dpId, "flow-mod cmd=add,table=0,prio=100 in_port=3 apply:output=1");
            DpctlExecute(dpId, "flow-mod cmd=add,table=0,prio=100 in_port=1 apply:output=3");
            DpctlExecute(dpId, "flow-mod cmd=add,table=0,prio=100 in_port=2 apply:output=3");
            m_flowModCount += 3;
        }
    }

  private:
    uint64_t m_sw0DpId;
    uint64_t m_sw1DpId;
    uint32_t m_sw0PgwPort;
    uint32_t m_sw0PrimPort;
    uint32_t m_sw0AltPort;
    uint32_t m_sw1PrimPort;
    uint32_t m_sw1AltPort;
    uint32_t m_sw1HostPort;
    uint16_t m_videoPort;
    bool m_videoSliceActive;
    uint32_t m_flowModCount;
};

NS_OBJECT_ENSURE_REGISTERED(EnergySdnController);

// ============================================================================
// Estado Global de Conectividade, Handovers, Energia e Algoritmo SDN
// ============================================================================
static uint32_t g_handoverCount = 0;
static std::vector<bool> g_gnbActiveState;
static std::vector<bool> g_gnbPinned; // Antenas mantidas obrigatoriamente para preservar MOS > 3.0
static std::vector<double> g_prbUtilization;
static std::map<uint16_t, uint32_t> g_cellIdToGnbIdx;
static std::map<uint64_t, uint16_t> g_ueImsiToCellId;

static std::vector<uint32_t>
ComputeUesPerGnb(uint32_t nGnbs)
{
    std::vector<uint32_t> counts(nGnbs, 0);
    for (const auto& kv : g_ueImsiToCellId)
    {
        auto it = g_cellIdToGnbIdx.find(kv.second);
        if (it != g_cellIdToGnbIdx.end() && it->second < nGnbs)
        {
            counts[it->second]++;
        }
    }
    return counts;
}

static void
UpdatePrbUtilizationFromUsers(uint32_t nGnbs, double bgRateKbps)
{
    auto counts = ComputeUesPerGnb(nGnbs);
    for (uint32_t i = 0; i < nGnbs; ++i)
    {
        if (!g_gnbActiveState[i])
        {
            g_prbUtilization[i] = 0.0;
        }
        else
        {
            double cellMbps = (counts[i] * bgRateKbps) / 1000.0;
            // Célula de 10 MHz (~20 Mbps efetivos por setor TDD)
            g_prbUtilization[i] = std::min(1.0, std::max(0.05, cellMbps / 20.0));
        }
    }
}

void
NotifyConnectionEstablishedUe(std::string context, uint64_t imsi, uint16_t cellId, uint16_t rnti)
{
    g_ueImsiToCellId[imsi] = cellId;
    if (g_ueImsiToCellId.size() <= 15 || g_ueImsiToCellId.size() % 20 == 0)
    {
        std::cout << "[" << std::fixed << std::setprecision(3) << Simulator::Now().GetSeconds()
                  << "s] UE RRC Conectado (" << g_ueImsiToCellId.size() << ") | IMSI: " << imsi
                  << " | CellId: " << cellId << " | RNTI: " << rnti << std::endl;
    }
}

void
NotifyHandoverStartUe(std::string context,
                      uint64_t imsi,
                      uint16_t cellId,
                      uint16_t rnti,
                      uint16_t targetCellId)
{
    if (g_handoverCount < 10)
    {
        std::cout << "[" << std::fixed << std::setprecision(3) << Simulator::Now().GetSeconds()
                  << "s] >>> HANDOVER START (X2) | IMSI: " << imsi << " | Origem Cell: " << cellId
                  << " -> Alvo Cell: " << targetCellId << std::endl;
    }
}

void
NotifyHandoverEndOkUe(std::string context, uint64_t imsi, uint16_t cellId, uint16_t rnti)
{
    g_handoverCount++;
    g_ueImsiToCellId[imsi] = cellId;
    if (g_handoverCount <= 10 || g_handoverCount % 15 == 0)
    {
        std::cout << "[" << std::fixed << std::setprecision(3) << Simulator::Now().GetSeconds()
                  << "s] <<< HANDOVER END OK (X2) #" << g_handoverCount << " | IMSI: " << imsi
                  << " | Nova Cell: " << cellId << std::endl;
    }
}

// ============================================================================
// 1. Modelo de Consumo Energético EARTH a cada 1s (para 10 gNBs)
// ============================================================================
void
CalculateEnergyConsumption(NodeContainer gnbNodes,
                           double bgRateKbps,
                           double& totalEnergyJoules,
                           double simTime)
{
    const double P_sleep = 39.0; // Watts em modo Sleep
    const double P_0 = 56.0;     // Watts ativa sem carga
    const double P_max = 6.3;    // Watts potência RF máxima
    const double delta_p = 2.6;  // Inclinação de carga

    UpdatePrbUtilizationFromUsers(gnbNodes.GetN(), bgRateKbps);

    double currentTotalPowerWatts = 0.0;
    uint32_t activeCount = 0;

    for (uint32_t i = 0; i < gnbNodes.GetN(); ++i)
    {
        if (!g_gnbActiveState[i])
        {
            currentTotalPowerWatts += P_sleep;
        }
        else
        {
            activeCount++;
            double p_gnb = P_0 + (delta_p * P_max * g_prbUtilization[i]);
            currentTotalPowerWatts += p_gnb;
        }
    }

    totalEnergyJoules += currentTotalPowerWatts * 1.0;

    std::cout << "[ENERGIA-EARTH] t=" << std::fixed << std::setprecision(1)
              << Simulator::Now().GetSeconds() << "s | gNBs Ativas: " << activeCount << "/"
              << gnbNodes.GetN() << " | Potencia: " << std::setprecision(2)
              << currentTotalPowerWatts << " W | Energia Acumulada: " << totalEnergyJoules
              << " J (" << (totalEnergyJoules / 3600.0) << " Wh)" << std::endl;

    if (Simulator::Now().GetSeconds() + 1.0 < simTime)
    {
        Simulator::Schedule(Seconds(1.0),
                            &CalculateEnergyConsumption,
                            gnbNodes,
                            bgRateKbps,
                            std::ref(totalEnergyJoules),
                            simTime);
    }
}

// ============================================================================
// 2. Sleep Mode em gNB (rampa suave 5 dBm -> -50 dBm para garantir Handover X2)
// ============================================================================
static void
ApplyDeepSleepTxPower(Ptr<NetDevice> gnbDev, uint32_t gnbIdx)
{
    if (gnbIdx < g_gnbActiveState.size() && !g_gnbActiveState[gnbIdx])
    {
        Ptr<NrGnbNetDevice> nrGnb = DynamicCast<NrGnbNetDevice>(gnbDev);
        nrGnb->GetPhy(0)->SetTxPower(-50.0);
    }
}

void
SetGnbSleepMode(Ptr<NetDevice> gnbDev, bool sleep, uint32_t gnbIdx = 0)
{
    Ptr<NrGnbNetDevice> nrGnb = DynamicCast<NrGnbNetDevice>(gnbDev);
    Ptr<NrGnbPhy> phy = nrGnb->GetPhy(0);
    if (sleep)
    {
        // Primeiro reduz para 5 dBm (dispara A3 RSRP mantendo sinalizacao RRC de handover)
        phy->SetTxPower(5.0);
        // Apos 350ms (handover concluido), entra em deep sleep (-50 dBm)
        Simulator::Schedule(MilliSeconds(350), &ApplyDeepSleepTxPower, gnbDev, gnbIdx);
    }
    else
    {
        phy->SetTxPower(38.0);
    }
}

// ============================================================================
// 3. Contexto do Algoritmo Iterativo SDN de Exclusao por Usuarios + MOS > 3.0
// ============================================================================
struct SdnAlgoContext
{
    uint32_t nGnbs;
    uint32_t nUes;
    double bgRateKbps;
    uint16_t videoPort;
    double stepPeriod;
    double minMosThreshold;
    double simTime;
    NetDeviceContainer gnbNetDev;
    Ptr<EnergySdnController> ctrl;
    Ptr<FlowMonitor> monitor;
    Ptr<Ipv4FlowClassifier> classifier;

    // Snapshot anterior para cálculo de MOS incremental na janela pós-exclusão
    uint64_t lastTxPkts = 0;
    uint64_t lastRxPkts = 0;
    double lastDelaySumSec = 0.0;
    int32_t candidateIdx = -1;
    uint32_t candidateUsersBefore = 0;
};

static double
ComputeWindowMos(Ptr<FlowMonitor> monitor,
                 Ptr<Ipv4FlowClassifier> classifier,
                 uint16_t videoPort,
                 uint64_t& lastTx,
                 uint64_t& lastRx,
                 double& lastDelaySumSec,
                 double& outLossPct,
                 double& outDelayMs)
{
    monitor->CheckForLostPackets();
    auto stats = monitor->GetFlowStats();

    uint64_t curTx = 0;
    uint64_t curRx = 0;
    double curDelaySum = 0.0;

    for (const auto& kv : stats)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(kv.first);
        if (t.destinationPort == videoPort || t.sourcePort == videoPort)
        {
            curTx += kv.second.txPackets;
            curRx += kv.second.rxPackets;
            curDelaySum += kv.second.delaySum.GetSeconds();
        }
    }

    uint64_t dTx = (curTx >= lastTx) ? (curTx - lastTx) : 0;
    uint64_t dRx = (curRx >= lastRx) ? (curRx - lastRx) : 0;
    double dDelay = (curDelaySum >= lastDelaySumSec) ? (curDelaySum - lastDelaySumSec) : 0.0;

    lastTx = curTx;
    lastRx = curRx;
    lastDelaySumSec = curDelaySum;

    outLossPct = (dTx > 0) ? (100.0 * static_cast<double>(dTx > dRx ? (dTx - dRx) : 0) / dTx) : 0.0;
    outDelayMs = (dRx > 0) ? (dDelay / dRx) * 1000.0 : 0.0;

    // Se nenhum pacote foi entregue na janela embora tenha havido transmissao, QoE colapsou
    if (dTx > 0 && dRx == 0)
    {
        return 1.0;
    }

    double mos = 4.5 - (outLossPct * 0.35) - (outDelayMs > 50.0 ? 0.8 : 0.0);
    if (outDelayMs > 120.0)
    {
        mos -= 0.7;
    }
    if (mos < 1.0)
        mos = 1.0;
    if (mos > 4.5)
        mos = 4.5;
    return mos;
}

void EvaluatePostExclusionAndSelectNext(SdnAlgoContext* ctx);

void
StartNextExclusionCandidate(SdnAlgoContext* ctx)
{
    double now = Simulator::Now().GetSeconds();
    if (now + ctx->stepPeriod >= ctx->simTime - 1.0)
    {
        std::cout << "\n[SDN-ALGO t=" << now << "s] Janela de otimizacao encerrada antes de simTime." << std::endl;
        return;
    }

    auto counts = ComputeUesPerGnb(ctx->nGnbs);

    // Conta antenas ativas e busca candidata nao fixada com MENOR numero de usuarios
    uint32_t activeCount = 0;
    int32_t bestGnb = -1;
    uint32_t minUsers = std::numeric_limits<uint32_t>::max();

    std::cout << "\n[SDN-ALGO t=" << std::fixed << std::setprecision(2) << now
              << "s] Distribuicao de UEs por Antena: ";
    for (uint32_t i = 0; i < ctx->nGnbs; ++i)
    {
        if (g_gnbActiveState[i])
        {
            activeCount++;
            std::cout << "gNB" << i << "=" << counts[i]
                      << (g_gnbPinned[i] ? "(MANTIDA)" : "") << " ";
            if (!g_gnbPinned[i] && counts[i] < minUsers)
            {
                minUsers = counts[i];
                bestGnb = static_cast<int32_t>(i);
            }
        }
        else
        {
            std::cout << "gNB" << i << "=SLEEP ";
        }
    }
    std::cout << std::endl;

    if (activeCount <= 1 || bestGnb < 0)
    {
        std::cout << "[SDN-ALGO] Convergencia atingida! Antenas ativas finais: " << activeCount
                  << "/" << ctx->nGnbs << std::endl;
        return;
    }

    // Snapshot pre-exclusao do FlowMonitor
    double dummyLoss = 0.0, dummyDelay = 0.0;
    ComputeWindowMos(ctx->monitor,
                     ctx->classifier,
                     ctx->videoPort,
                     ctx->lastTxPkts,
                     ctx->lastRxPkts,
                     ctx->lastDelaySumSec,
                     dummyLoss,
                     dummyDelay);

    ctx->candidateIdx = bestGnb;
    ctx->candidateUsersBefore = minUsers;

    std::cout << "[SDN-ALGO] Critério (menor carga): selecionada gNB " << bestGnb
              << " com " << minUsers << " usuarios -> colocando em SLEEP MODE e ajustando Switch SDN..."
              << std::endl;

    // 1) Atualiza regras OpenFlow nos switches SDN para proteger video e redirecionar carga
    std::ostringstream reason;
    reason << "Pre-exclusao gNB " << bestGnb << " (" << minUsers << " UEs)";
    ctx->ctrl->ActivateVideoQoSSlice(reason.str());
    if (activeCount <= 5)
    {
        ctx->ctrl->UpdateBackhaulFlowPolicy(true, "Consolidacao alta -> liberar banda no backhaul");
    }

    // 2) Desliga gNB candidata -> dispara Handover X2 suave
    g_gnbActiveState[bestGnb] = false;
    SetGnbSleepMode(ctx->gnbNetDev.Get(bestGnb), true, bestGnb);

    // 3) Agenda verificacao de MOS pos-exclusao apos janela de estabilizacao
    Simulator::Schedule(Seconds(ctx->stepPeriod), &EvaluatePostExclusionAndSelectNext, ctx);
}

void
EvaluatePostExclusionAndSelectNext(SdnAlgoContext* ctx)
{
    double now = Simulator::Now().GetSeconds();
    double winLossPct = 0.0;
    double winDelayMs = 0.0;
    double postMos = ComputeWindowMos(ctx->monitor,
                                      ctx->classifier,
                                      ctx->videoPort,
                                      ctx->lastTxPkts,
                                      ctx->lastRxPkts,
                                      ctx->lastDelaySumSec,
                                      winLossPct,
                                      winDelayMs);

    uint32_t connectedUes = g_ueImsiToCellId.size();
    uint32_t activeCount = 0;
    for (bool st : g_gnbActiveState)
    {
        if (st)
            activeCount++;
    }

    std::cout << "[SDN-ALGO t=" << std::fixed << std::setprecision(2) << now
              << "s] POS-EXCLUSAO gNB " << ctx->candidateIdx << ": Perda=" << winLossPct
              << "% | Atraso=" << winDelayMs << "ms | MOS=" << postMos
              << " | UEs Conectados=" << connectedUes << "/" << ctx->nUes << std::endl;

    if (postMos > ctx->minMosThreshold && connectedUes >= ctx->nUes)
    {
        std::cout << "[SDN-ALGO] DECISAO: MOS (" << postMos << ") > " << ctx->minMosThreshold
                  << " -> gNB " << ctx->candidateIdx << " EXCLUIDA (Sleep Mode mantido)! Ativas: "
                  << activeCount << "/" << ctx->nGnbs << std::endl;
    }
    else
    {
        std::cout << "[SDN-ALGO] DECISAO: MOS (" << postMos << ") <= " << ctx->minMosThreshold
                  << " -> CRITERIO VIOLADO! Reativando e MANTENDO gNB " << ctx->candidateIdx
                  << " ATIVA!" << std::endl;
        g_gnbActiveState[ctx->candidateIdx] = true;
        g_gnbPinned[ctx->candidateIdx] = true;
        SetGnbSleepMode(ctx->gnbNetDev.Get(ctx->candidateIdx), false, ctx->candidateIdx);
        ctx->ctrl->UpdateBackhaulFlowPolicy(true, "Reativacao de gNB para preservar MOS > 3.0");
    }

    ctx->candidateIdx = -1;
    Simulator::Schedule(Seconds(0.25), &StartNextExclusionCandidate, ctx);
}

void
VerifyConnectivityAudit(uint32_t nUes, uint32_t nGnbs, SdnAlgoContext* ctx)
{
    auto counts = ComputeUesPerGnb(nGnbs);
    double loss = 0.0, delay = 0.0;
    double mos = ComputeWindowMos(ctx->monitor,
                                  ctx->classifier,
                                  ctx->videoPort,
                                  ctx->lastTxPkts,
                                  ctx->lastRxPkts,
                                  ctx->lastDelaySumSec,
                                  loss,
                                  delay);
    std::cout << "\n==================== AUDITORIA DE CONECTIVIDADE (t="
              << std::fixed << std::setprecision(2) << Simulator::Now().GetSeconds()
              << "s) ====================" << std::endl;
    std::cout << "UEs com RRC ConnectionEstablished: " << g_ueImsiToCellId.size() << " / " << nUes
              << (g_ueImsiToCellId.size() == nUes ? " [100% CONECTADOS!]" : " [ATENCAO: FALTAM UEs!]")
              << std::endl;
    std::cout << "Baseline Pre-Sleep (Video Tx=" << ctx->lastTxPkts << " Rx=" << ctx->lastRxPkts
              << "): Perda=" << loss << "% | Atraso=" << delay << "ms | MOS=" << mos << std::endl;
    for (uint32_t i = 0; i < nGnbs; ++i)
    {
        std::cout << "  - gNB " << i << ": " << counts[i] << " UEs conectados" << std::endl;
    }
    std::cout << "================================================================================\n"
              << std::endl;
}

int
main(int argc, char* argv[])
{
    bool enableSdn = true;                      // 1 = Com SDN OpenFlow 1.3; 0 = Sem SDN (Static Sleep)
    uint32_t nUes = 100;                        // 100 usuários
    uint32_t nGnbs = 10;                        // 10 antenas (gNBs)
    std::string bgRate = "300kbps";             // 300 kbps por UE concorrente
    double bgRateKbps = 300.0;
    double simTime = 16.0;                      // 16s para cobrir todas as iteracoes de exclusao + video
    double minMosThreshold = 3.0;               // Critério: MOS pós-exclusão > 3.0
    double stepPeriod = 1.0;                    // Janela de observacao pos-exclusao por antena
    std::string traceFile = "st_akiyo_h264.st"; // Vídeo H.264 libx264 500k

    CommandLine cmd(__FILE__);
    cmd.AddValue("enableSdn", "Habilitar controlador SDN OpenFlow e algoritmo MOS (1=Sim, 0=Nao)", enableSdn);
    cmd.AddValue("nUes", "Numero total de UEs na rede (padrao 100)", nUes);
    cmd.AddValue("nGnbs", "Numero de antenas gNB (padrao 10)", nGnbs);
    cmd.AddValue("bgRate", "Taxa por UE concorrente (padrao 300kbps)", bgRate);
    cmd.AddValue("simTime", "Tempo total de simulacao (s) (padrao 16.0)", simTime);
    cmd.AddValue("minMos", "Limiar minimo de MOS pos-exclusao (padrao 3.0)", minMosThreshold);
    cmd.AddValue("traceFile", "Arquivo de trace EvalVid (.st)", traceFile);
    cmd.Parse(argc, argv);

    if (nUes < 10)
    {
        nUes = 10;
    }
    if (nGnbs < 2)
    {
        nGnbs = 2;
    }
    bgRateKbps = DataRate(bgRate).GetBitRate() / 1000.0;

    // Verifica arquivo de trace (garante arquivo nao-vazio)
    std::ifstream ftest(traceFile, std::ios::ate);
    if (!ftest.good() || ftest.tellg() == 0)
    {
        std::ifstream fallback("st_akiyo_cif.st", std::ios::ate);
        if (fallback.good() && fallback.tellg() > 0)
        {
            traceFile = "st_akiyo_cif.st";
        }
        else
        {
            NS_FATAL_ERROR("Nenhum arquivo de trace EvalVid (.st) valido encontrado! Gere st_akiyo_h264.st antes de rodar.");
        }
    }

    Config::SetDefault("ns3::ThreeGppChannelModel::UpdatePeriod", TimeValue(MilliSeconds(0)));
    Config::SetDefault("ns3::NrRlcUm::MaxTxBufferSize", UintegerValue(10 * 1024 * 1024));

    // 1. Criar 10 gNBs e 100 UEs (Cenario Estadio de Futebol)
    NodeContainer gnbNodes;
    gnbNodes.Create(nGnbs);

    NodeContainer ueNodes;
    ueNodes.Create(nUes);

    Ptr<Node> remoteHost = CreateObject<Node>();
    InternetStackHelper internet;
    internet.Install(remoteHost);

    // 2. Estadio de Futebol: 10 gNBs no anel interno da cobertura (a=65m, b=45m, z=25m)
    //    apontando para fora em direcao as arquibancadas (setores de 36 graus com antena diretiva 3GPP)
    const double gnbRingA = 65.0;
    const double gnbRingB = 45.0;
    const double standA = 120.0;
    const double standB = 85.0;
    Ptr<ListPositionAllocator> gnbPos = CreateObject<ListPositionAllocator>();
    for (uint32_t i = 0; i < nGnbs; ++i)
    {
        double theta = (2.0 * M_PI * i) / nGnbs;
        double gx = gnbRingA * std::cos(theta);
        double gy = gnbRingB * std::sin(theta);
        gnbPos->Add(Vector(gx, gy, 25.0));
    }

    MobilityHelper gnbMobility;
    gnbMobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    gnbMobility.SetPositionAllocator(gnbPos);
    gnbMobility.Install(gnbNodes);

    // UE 0 (Cliente de Vídeo EvalVid): torcedor caminhando pela arquibancada do setor 0
    MobilityHelper ue0Mobility;
    ue0Mobility.SetMobilityModel("ns3::ConstantVelocityMobilityModel");
    ue0Mobility.Install(ueNodes.Get(0));
    ueNodes.Get(0)->GetObject<ConstantVelocityMobilityModel>()->SetPosition(Vector(115.0, 5.0, 2.5));
    ueNodes.Get(0)->GetObject<ConstantVelocityMobilityModel>()->SetVelocity(Vector(-1.0, 5.0, 0.0));

    // UEs 1..99 distribuídos de forma heterogênea pelos 10 setores da arquibancada (soma = 100 UEs)
    std::vector<uint32_t> weights = {4, 6, 8, 12, 15, 5, 7, 10, 14, 18};
    uint32_t ueIdx = 1;
    for (uint32_t g = 0; g < nGnbs && ueIdx < nUes; ++g)
    {
        uint32_t quota = (g < weights.size()) ? weights[g] : (nUes - ueIdx);
        if (g == nGnbs - 1)
        {
            quota = nUes - ueIdx;
        }
        double baseTheta = (2.0 * M_PI * g) / nGnbs;
        for (uint32_t c = 0; c < quota && ueIdx < nUes; ++c, ++ueIdx)
        {
            MobilityHelper bgMob;
            bgMob.SetMobilityModel("ns3::ConstantPositionMobilityModel");
            bgMob.Install(ueNodes.Get(ueIdx));
            double dTheta = ((static_cast<double>(c) / std::max(1u, quota)) - 0.5) * (0.35 * M_PI / nGnbs);
            double tierScale = 0.88 + 0.06 * (c % 4); // Arquibancada (0.88 .. 1.06)
            double ux = standA * tierScale * std::cos(baseTheta + dTheta);
            double uy = standB * tierScale * std::sin(baseTheta + dTheta);
            double uz = 1.5 + 2.0 * (c % 4); // Degraus da arquibancada
            ueNodes.Get(ueIdx)->GetObject<ConstantPositionMobilityModel>()->SetPosition(
                Vector(ux, uy, uz));
        }
    }

    // 3. Configuração 5G-LENA NR SA + Handover X2 + Escalonador OFDMA PF
    Ptr<NrPointToPointEpcHelper> epcHelper = CreateObject<NrPointToPointEpcHelper>();
    Ptr<IdealBeamformingHelper> beamformingHelper = CreateObject<IdealBeamformingHelper>();
    beamformingHelper->SetAttribute("BeamformingMethod",
                                    TypeIdValue(DirectPathBeamforming::GetTypeId()));
    Ptr<NrHelper> nrHelper = CreateObject<NrHelper>();

    nrHelper->SetBeamformingHelper(beamformingHelper);
    nrHelper->SetEpcHelper(epcHelper);
    nrHelper->SetSchedulerTypeId(TypeId::LookupByName("ns3::NrMacSchedulerOfdmaPF"));
    nrHelper->SetSchedulerAttribute("EnableSrsInFSlots", BooleanValue(false));
    nrHelper->SetSchedulerAttribute("EnableSrsInUlSlots", BooleanValue(false));

    nrHelper->SetHandoverAlgorithmType("ns3::NrA3RsrpHandoverAlgorithm");
    nrHelper->SetHandoverAlgorithmAttribute("Hysteresis", DoubleValue(1.5));
    nrHelper->SetHandoverAlgorithmAttribute("TimeToTrigger", TimeValue(MilliSeconds(64)));

    // Canal 3.5 GHz (n78 5G NR estadio), 100 MHz (1 CC), Numerologia 0 (15 kHz SCS), UMi LOS
    Ptr<NrChannelHelper> channelHelper = CreateObject<NrChannelHelper>();
    channelHelper->ConfigureFactories("UMi", "LOS", "ThreeGpp");
    channelHelper->SetPathlossAttribute("ShadowingEnabled", BooleanValue(false));

    CcBwpCreator ccBwpCreator;
    CcBwpCreator::SimpleOperationBandConf bandConf(3.5e9, 100e6, 1);
    OperationBandInfo band = ccBwpCreator.CreateOperationBandContiguousCc(bandConf);
    channelHelper->AssignChannelsToBands({band});
    BandwidthPartInfoPtrVector allBwps = CcBwpCreator::GetAllBwps({band});

    nrHelper->SetGnbPhyAttribute("TxPower", DoubleValue(38.0));
    nrHelper->SetGnbPhyAttribute("Numerology", UintegerValue(0));
    nrHelper->SetGnbAntennaAttribute("NumRows", UintegerValue(2));
    nrHelper->SetGnbAntennaAttribute("NumColumns", UintegerValue(4));
    nrHelper->SetGnbAntennaAttribute("DowntiltAngle", DoubleValue(15.0 * M_PI / 180.0));
    nrHelper->SetGnbAntennaAttribute("AntennaElement",
                                     PointerValue(CreateObject<ThreeGppAntennaModel>()));

    nrHelper->SetUeAntennaAttribute("NumRows", UintegerValue(2));
    nrHelper->SetUeAntennaAttribute("NumColumns", UintegerValue(2));
    nrHelper->SetUeAntennaAttribute("AntennaElement",
                                     PointerValue(CreateObject<IsotropicAntennaModel>()));

    NetDeviceContainer gnbNetDev = nrHelper->InstallGnbDevice(gnbNodes, allBwps);
    NetDeviceContainer ueNetDev = nrHelper->InstallUeDevice(ueNodes, allBwps);

    // Orienta cada antena setorial do estadio para fora (em [-PI, PI], na direcao de sua arquibancada)
    for (uint32_t i = 0; i < nGnbs; ++i)
    {
        double theta = (2.0 * M_PI * i) / nGnbs;
        if (theta > M_PI)
        {
            theta -= 2.0 * M_PI;
        }
        Ptr<NrGnbPhy> gnbPhy = NrHelper::GetGnbPhy(gnbNetDev.Get(i), 0);
        Ptr<UniformPlanarArray> ant =
            DynamicCast<UniformPlanarArray>(gnbPhy->GetSpectrumPhy()->GetAntenna());
        if (ant)
        {
            ant->SetAttribute("BearingAngle", DoubleValue(theta));
        }
    }

    for (uint32_t i = 0; i < nGnbs; ++i)
    {
        uint16_t cid = DynamicCast<NrGnbNetDevice>(gnbNetDev.Get(i))->GetCellId();
        g_cellIdToGnbIdx[cid] = i;
    }

    nrHelper->AddX2Interface(gnbNodes);

    internet.Install(ueNodes);
    Ipv4InterfaceContainer ueIpIface = epcHelper->AssignUeIpv4Address(NetDeviceContainer(ueNetDev));

    // CRÍTICO: Configura rota padrão (Default Gateway EPC) em TODOS os UEs para alcançarem 10.1.1.x!
    Ipv4StaticRoutingHelper routingHelper;
    Ipv4Address ueDefaultGw = epcHelper->GetUeDefaultGatewayAddress();
    for (uint32_t i = 0; i < nUes; ++i)
    {
        Ptr<Ipv4StaticRouting> ueStaticRouting =
            routingHelper.GetStaticRouting(ueNodes.Get(i)->GetObject<Ipv4>());
        ueStaticRouting->SetDefaultRoute(ueDefaultGw, 1);
    }

    nrHelper->AttachToClosestGnb(ueNetDev, gnbNetDev);

    // Portadora QoS GBR dedicada para fluxo de video (porta 4000) no UE 0
    uint16_t videoPort = 4000;
    NrQosFlow dlVideoFlow(NrQosFlow::GBR_CONV_VIDEO);
    Ptr<NrQosRule> dlVideoRule = Create<NrQosRule>();
    NrQosRule::PacketFilter dlPf;
    dlPf.remotePortStart = videoPort;
    dlPf.remotePortEnd = videoPort;
    dlVideoRule->Add(dlPf);
    nrHelper->ActivateDedicatedQosFlow(ueNetDev.Get(0), dlVideoFlow, dlVideoRule);

    // 4. Backhaul SDN OpenFlow 1.3 com Controlador Programável EnergySdnController
    Ptr<Node> pgw = epcHelper->GetPgwNode();
    NodeContainer sdnSwitches;
    sdnSwitches.Create(2); // Switch 0 (PGW/Core) e Switch 1 (Aggregation/RemoteHost)
    Ptr<Node> ofControllerNode = CreateObject<Node>();

    CsmaHelper csmaEdge;
    csmaEdge.SetChannelAttribute("DataRate", DataRateValue(DataRate("1Gbps")));
    csmaEdge.SetChannelAttribute("Delay", TimeValue(MicroSeconds(1)));

    // Enlace Primário (25 Mbps, fila pequena de 30 pacotes -> congestiona sob 100 UEs sem QoS)
    CsmaHelper csmaPrimary;
    csmaPrimary.SetChannelAttribute("DataRate", DataRateValue(DataRate("25Mbps")));
    csmaPrimary.SetChannelAttribute("Delay", TimeValue(MicroSeconds(50)));

    // Fatia Alternativa SDN (100 Mbps, baixa latência)
    CsmaHelper csmaAltSlice;
    csmaAltSlice.SetChannelAttribute("DataRate", DataRateValue(DataRate("100Mbps")));
    csmaAltSlice.SetChannelAttribute("Delay", TimeValue(MicroSeconds(5)));

    NetDeviceContainer sw0ToPgw = csmaEdge.Install(NodeContainer(sdnSwitches.Get(0), pgw));
    NetDeviceContainer sw0ToSw1Primary =
        csmaPrimary.Install(NodeContainer(sdnSwitches.Get(0), sdnSwitches.Get(1)));
    NetDeviceContainer sw0ToSw1Alt =
        csmaAltSlice.Install(NodeContainer(sdnSwitches.Get(0), sdnSwitches.Get(1)));
    NetDeviceContainer sw1ToHost = csmaEdge.Install(NodeContainer(sdnSwitches.Get(1), remoteHost));

    DynamicCast<CsmaNetDevice>(sw0ToSw1Primary.Get(0))->GetQueue()->SetMaxSize(QueueSize("30p"));
    DynamicCast<CsmaNetDevice>(sw0ToSw1Primary.Get(1))->GetQueue()->SetMaxSize(QueueSize("30p"));

    // Ordem fixa de portas:
    // sw0: Port 1 = PGW, Port 2 = Primary, Port 3 = AltSlice
    NetDeviceContainer sw0Ports;
    sw0Ports.Add(sw0ToPgw.Get(0));
    sw0Ports.Add(sw0ToSw1Primary.Get(0));
    sw0Ports.Add(sw0ToSw1Alt.Get(0));

    // sw1: Port 1 = Primary, Port 2 = AltSlice, Port 3 = RemoteHost
    NetDeviceContainer sw1Ports;
    sw1Ports.Add(sw0ToSw1Primary.Get(1));
    sw1Ports.Add(sw0ToSw1Alt.Get(1));
    sw1Ports.Add(sw1ToHost.Get(0));

    Ptr<EnergySdnController> sdnCtrl = CreateObject<EnergySdnController>();
    Ptr<OFSwitch13InternalHelper> of13Helper = CreateObject<OFSwitch13InternalHelper>();
    of13Helper->InstallController(ofControllerNode, sdnCtrl);
    OFSwitch13DeviceContainer sw0Devs = of13Helper->InstallSwitch(sdnSwitches.Get(0), sw0Ports);
    OFSwitch13DeviceContainer sw1Devs = of13Helper->InstallSwitch(sdnSwitches.Get(1), sw1Ports);
    of13Helper->CreateOpenFlowChannels();

    sdnCtrl->ConfigureTopologyIds(sw0Devs.Get(0)->GetDpId(), sw1Devs.Get(0)->GetDpId(), videoPort);

    Ipv4AddressHelper ipv4;
    ipv4.SetBase("10.1.1.0", "255.255.255.0");
    NetDeviceContainer edgeDevs;
    edgeDevs.Add(sw0ToPgw.Get(1));   // PGW
    edgeDevs.Add(sw1ToHost.Get(1));  // RemoteHost
    Ipv4InterfaceContainer edgeIfaces = ipv4.Assign(edgeDevs);

    Ipv4Address pgwIp = edgeIfaces.GetAddress(0);
    Ipv4Address remoteHostIp = edgeIfaces.GetAddress(1);

    // Rotas estáticas com índice real da interface (nunca hardcoded!)
    uint32_t rhIfIdx = remoteHost->GetObject<Ipv4>()->GetInterfaceForDevice(sw1ToHost.Get(1));
    routingHelper.GetStaticRouting(remoteHost->GetObject<Ipv4>())
        ->AddNetworkRouteTo(Ipv4Address("7.0.0.0"), Ipv4Mask("255.0.0.0"), pgwIp, rhIfIdx);

    uint32_t pgwIfIdx = pgw->GetObject<Ipv4>()->GetInterfaceForDevice(sw0ToPgw.Get(1));
    routingHelper.GetStaticRouting(pgw->GetObject<Ipv4>())
        ->AddNetworkRouteTo(Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), remoteHostIp, pgwIfIdx);

    // 5. Aplicação EvalVid: Streaming H.264 Downlink (Porta UDP 4000)
    EvalvidServerHelper videoServer(videoPort);
    videoServer.SetAttribute("SenderTraceFilename", StringValue(traceFile));
    videoServer.SetAttribute("SenderDumpFilename", StringValue("sd_dl_video"));
    videoServer.SetAttribute("PacketPayload", UintegerValue(1014));
    ApplicationContainer serverApp = videoServer.Install(remoteHost);
    serverApp.Start(Seconds(0.8));
    serverApp.Stop(Seconds(simTime - 0.5));

    EvalvidClientHelper videoClient(remoteHostIp, videoPort);
    videoClient.SetAttribute("ReceiverDumpFilename", StringValue("rd_dl_video"));
    ApplicationContainer clientApp = videoClient.Install(ueNodes.Get(0));
    clientApp.Start(Seconds(1.0));
    clientApp.Stop(Seconds(simTime - 0.2));

    // 6. Tráfego Concorrente: 99 UEs consumindo 300 kbps cada (~30 Mbps agregados)
    std::vector<Ptr<PacketSink>> bgSinks;
    for (uint32_t i = 1; i < nUes; ++i)
    {
        Ipv4Address bgUeAddr = ueIpIface.GetAddress(i);
        uint16_t bgPort = 5000 + i;

        PacketSinkHelper sink("ns3::UdpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), bgPort));
        ApplicationContainer sinkApp = sink.Install(ueNodes.Get(i));
        sinkApp.Start(Seconds(0.5));
        bgSinks.push_back(DynamicCast<PacketSink>(sinkApp.Get(0)));

        OnOffHelper onOff("ns3::UdpSocketFactory", InetSocketAddress(bgUeAddr, bgPort));
        onOff.SetConstantRate(DataRate(bgRate), 1400);
        ApplicationContainer srcApp = onOff.Install(remoteHost);
        srcApp.Start(Seconds(1.20 + i * 0.005)); // Escalonamento evita rajada simultanea na fila
        srcApp.Stop(Seconds(simTime - 0.2));
    }

    // Callbacks RRC / Handover
    Config::Connect("/NodeList/*/DeviceList/*/NrUeRrc/ConnectionEstablished",
                    MakeCallback(&NotifyConnectionEstablishedUe));
    Config::Connect("/NodeList/*/DeviceList/*/NrUeRrc/HandoverStart",
                    MakeCallback(&NotifyHandoverStartUe));
    Config::Connect("/NodeList/*/DeviceList/*/NrUeRrc/HandoverEndOk",
                    MakeCallback(&NotifyHandoverEndOkUe));

    // 7. Modelo de Energia EARTH (10 antenas)
    g_gnbActiveState.assign(nGnbs, true);
    g_gnbPinned.assign(nGnbs, false);
    g_prbUtilization.assign(nGnbs, 0.30);
    double totalEnergyJoules = 0.0;

    Simulator::Schedule(Seconds(1.0),
                        &CalculateEnergyConsumption,
                        gnbNodes,
                        bgRateKbps,
                        std::ref(totalEnergyJoules),
                        simTime);

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());

    // Auditoria inicial de conectividade em t = 2.5s
    SdnAlgoContext algoCtx;
    algoCtx.nGnbs = nGnbs;
    algoCtx.nUes = nUes;
    algoCtx.bgRateKbps = bgRateKbps;
    algoCtx.videoPort = videoPort;
    algoCtx.stepPeriod = stepPeriod;
    algoCtx.minMosThreshold = minMosThreshold;
    algoCtx.simTime = simTime;
    algoCtx.gnbNetDev = gnbNetDev;
    algoCtx.ctrl = sdnCtrl;
    algoCtx.monitor = monitor;
    algoCtx.classifier = classifier;

    Simulator::Schedule(Seconds(2.5), &VerifyConnectivityAudit, nUes, nGnbs, &algoCtx);

    if (enableSdn)
    {
        Simulator::Schedule(Seconds(0.5),
                            &EnergySdnController::ActivateVideoQoSSlice,
                            sdnCtrl,
                            "Ativacao QoS Inicial");
        Simulator::Schedule(Seconds(3.0), &StartNextExclusionCandidate, &algoCtx);
    }
    else
    {
        // Sem SDN: nao ha controlador para desligar antenas; todas as 10 gNBs permanecem ativas
        std::cout << "[SEM-SDN] Todas as " << nGnbs
                  << " antenas permanecerao ATIVAS (0 em Sleep Mode)." << std::endl;
    }

    std::cout << "\n==========================================================================" << std::endl;
    std::cout << (enableSdn ? " INICIANDO SIMULACAO CENARIO 2 - COM GERENCIA SDN (OpenFlow 1.3)"
                            : " INICIANDO SIMULACAO CENARIO 1 - SEM GERENCIA SDN (Baseline)")
              << std::endl;
    std::cout << " Antenas: " << nGnbs << " gNBs (Estadio 10 Setores) | Usuarios: " << nUes << " UEs (" << bgRate << ")" << std::endl;
    std::cout << " SimTime: " << simTime << "s | Trace: " << traceFile << " | Limiar MOS > " << minMosThreshold << std::endl;
    std::cout << "==========================================================================\n" << std::endl;

    Simulator::Stop(Seconds(simTime));
    Simulator::Run();

    // 8. Verificacao final de trafego e metricas
    monitor->CheckForLostPackets();
    auto stats = monitor->GetFlowStats();

    double dlMbps = 0.0;
    double dlDelayMs = 0.0;
    double dlJitterMs = 0.0;
    double dlLossPct = 0.0;
    uint64_t txPkts = 0;
    uint64_t rxPkts = 0;
    double dlDuration = 0.0;
    double delaySumSec = 0.0;
    double jitterSumSec = 0.0;
    uint64_t rxBytes = 0;

    uint64_t bgTxPkts = 0, bgRxPkts = 0;
    double bgDelaySum = 0.0;
    for (const auto& kv : stats)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(kv.first);
        // Downlink EvalVid server envia da porta 4000 (sourcePort == 4000)
        if (t.sourcePort == videoPort)
        {
            txPkts += kv.second.txPackets;
            rxPkts += kv.second.rxPackets;
            rxBytes += kv.second.rxBytes;
            delaySumSec += kv.second.delaySum.GetSeconds();
            jitterSumSec += kv.second.jitterSum.GetSeconds();
            if (kv.second.rxPackets > 0)
            {
                double d = (kv.second.timeLastRxPacket - kv.second.timeFirstTxPacket).GetSeconds();
                if (d > dlDuration)
                    dlDuration = d;
            }
        }
        else if (t.destinationPort >= 5000 && t.destinationPort < 5200)
        {
            bgTxPkts += kv.second.txPackets;
            bgRxPkts += kv.second.rxPackets;
            bgDelaySum += kv.second.delaySum.GetSeconds();
        }
    }
    double bgLossPct = (bgTxPkts > 0) ? (100.0 * (bgTxPkts - bgRxPkts) / bgTxPkts) : 0.0;
    double bgDelayMs = (bgRxPkts > 0) ? (bgDelaySum / bgRxPkts) * 1000.0 : 0.0;
    std::cout << "[TRAFEGO-FUNDO] BG Tx=" << bgTxPkts << " Rx=" << bgRxPkts
              << " Perda=" << std::fixed << std::setprecision(2) << bgLossPct
              << "% Atraso=" << bgDelayMs << "ms" << std::endl;

    if (rxPkts > 0)
    {
        dlMbps = (dlDuration > 0.0) ? (rxBytes * 8.0 / dlDuration / 1e6) : 0.0;
        dlDelayMs = (delaySumSec / rxPkts) * 1000.0;
        dlJitterMs = (rxPkts > 1) ? (jitterSumSec / (rxPkts - 1)) * 1000.0 : 0.0;
    }
    dlLossPct = (txPkts > 0) ? ((double)(txPkts - rxPkts) / txPkts) * 100.0 : 100.0;

    uint32_t bgUesReceiving = 0;
    for (const auto& s : bgSinks)
    {
        if (s && s->GetTotalRx() > 0)
            bgUesReceiving++;
    }
    uint32_t totalDataConnected = bgUesReceiving + (rxPkts > 0 ? 1 : 0);

    uint32_t finalActiveGnbs = 0;
    for (bool st : g_gnbActiveState)
    {
        if (st)
            finalActiveGnbs++;
    }

    double estimatedPsnr = 42.0 - (dlLossPct * 2.8);
    if (estimatedPsnr < 18.0)
        estimatedPsnr = 18.0;
    double estimatedMos = 4.5 - (dlLossPct * 0.35) - (dlDelayMs > 50.0 ? 0.8 : 0.0);
    if (estimatedMos < 1.0)
        estimatedMos = 1.0;
    if (estimatedMos > 4.5)
        estimatedMos = 4.5;

    // Energia de referencia caso todas as 10 gNBs ficassem ativas
    double baselineEnergy10Gnbs = (56.0 + 2.6 * 6.3 * 0.16) * nGnbs * (simTime - 1.0);
    double energySavedJoules = baselineEnergy10Gnbs - totalEnergyJoules;
    double energySavedPct =
        (baselineEnergy10Gnbs > 0) ? (energySavedJoules / baselineEnergy10Gnbs * 100.0) : 0.0;

    std::cout << (enableSdn ? "\n==================== RESULTADOS FINAIS (CENARIO 2 - COM SDN) ===================="
                            : "\n==================== RESULTADOS FINAIS (CENARIO 1 - SEM SDN) ====================")
              << std::endl;
    std::cout << "Conectividade RRC: " << g_ueImsiToCellId.size() << "/" << nUes
              << " UEs | Trafego Dados Recebido: " << totalDataConnected << "/" << nUes << " UEs" << std::endl;
    std::cout << "Antenas Finais Ativas: " << finalActiveGnbs << " / " << nGnbs
              << " (" << (nGnbs - finalActiveGnbs) << " em Sleep Mode)" << std::endl;
    std::cout << "Regras OpenFlow Aplicadas (FlowMods): " << sdnCtrl->GetFlowModCount() << std::endl;
    std::cout << "Energia Total Consumida: " << std::fixed << std::setprecision(2) << totalEnergyJoules
              << " Joules (" << (totalEnergyJoules / 3600.0) << " Wh)" << std::endl;
    std::cout << "Economia Energetica: " << energySavedJoules << " J (" << std::setprecision(1)
              << energySavedPct << "% menor!)" << std::endl;
    std::cout << "Handovers X2 Realizados: " << g_handoverCount << std::endl;
    std::cout << "--- Metricas de QoS / QoE do Video (Tx=" << txPkts << " Rx=" << rxPkts << ") ---" << std::endl;
    std::cout << "Vazao Recebida: " << std::setprecision(3) << dlMbps << " Mbps" << std::endl;
    std::cout << "Atraso Medio: " << std::setprecision(2) << dlDelayMs << " ms | Jitter: " << dlJitterMs
              << " ms" << std::endl;
    std::cout << "Taxa de Perda de Pacotes: " << std::setprecision(2) << dlLossPct << " %" << std::endl;
    std::cout << "PSNR Estimado: " << std::setprecision(2) << estimatedPsnr << " dB (Minimo exigido: 30 dB)"
              << std::endl;
    std::cout << "MOS Estimado: " << std::setprecision(2) << estimatedMos << " / 5.0 (Minimo aceitavel: 3.0)"
              << std::endl;
    std::cout << "==================================================================================\n"
              << std::endl;

    Simulator::Destroy();
    return 0;
}
