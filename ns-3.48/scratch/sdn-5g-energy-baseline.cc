/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/**
 * UNIFESSPA - Disciplina: Gerência de Redes de Computadores
 * Grupo 1 - Tema 4: Eficiência Energética vs. Qualidade de Vídeo
 *
 * CENÁRIO 1: BASELINE (SEM GERÊNCIA SDN)
 * - 10 gNBs multi-célula (UMa, grade 2x5) com X2 Handover ativo.
 * - 100 Usuários Móveis (1 fluxo de vídeo EvalVid H.264 + 99 UEs de carga a 300 kbps).
 * - Backhaul tradicional com fila FIFO compartilhada única (Sem OpenFlow / Sem QoS).
 * - Cell Sleep Mode estático em t = 4.0s (desliga 6 das 10 gNBs sem critério adaptativo de MOS).
 * - Modelo EARTH: P_sleep = 39 W, P_0 = 56 W, P_max = 6.3 W, delta_p = 2.6.
 * - Efeito: Sem priorização SDN nem verificação pós-exclusão de MOS, o acúmulo de tráfego
 *   satura a fila FIFO do backhaul tradicional, causando perdas, atraso alto e queda do MOS (< 3.0).
 */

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
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("Sdn5gEnergyBaseline");

static uint32_t g_handoverCount = 0;
static std::vector<bool> g_gnbActiveState;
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
                  << "s] >>> HANDOVER START (X2) | IMSI: " << imsi << " | Origem: " << cellId
                  << " -> Alvo: " << targetCellId << std::endl;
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
// 1. Cálculo de Consumo Energético (Modelo EARTH) a cada 1s (10 gNBs)
// ============================================================================
void
CalculateEnergyConsumption(NodeContainer gnbNodes,
                           double bgRateKbps,
                           double& totalEnergyJoules,
                           double simTime)
{
    const double P_sleep = 39.0; // Watts em Sleep Mode
    const double P_0 = 56.0;     // Watts ativa sem carga
    const double P_max = 6.3;    // Watts potência RF máxima (38 dBm)
    const double delta_p = 2.6;  // Inclinação de carga sob tráfego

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
// 2. Coloca uma gNB em Sleep Mode (reduz TxPower para disparar Handover A3)
// ============================================================================
void
SetGnbSleepMode(Ptr<NetDevice> gnbDev, bool sleep)
{
    Ptr<NrGnbNetDevice> nrGnb = DynamicCast<NrGnbNetDevice>(gnbDev);
    Ptr<NrGnbPhy> phy = nrGnb->GetPhy(0);
    if (sleep)
    {
        phy->SetTxPower(-50.0);
    }
    else
    {
        phy->SetTxPower(38.0);
    }
}

void
TriggerGnbSleepAction(uint32_t gnbIdx, NetDeviceContainer gnbNetDev, bool sleep)
{
    if (gnbIdx < g_gnbActiveState.size())
    {
        g_gnbActiveState[gnbIdx] = !sleep;
    }
    SetGnbSleepMode(gnbNetDev.Get(gnbIdx), sleep);
    std::cout << "[SLEEP-MODE TRIGGER (ESTATICO)] t=" << Simulator::Now().GetSeconds()
              << "s | gNB " << gnbIdx
              << (sleep ? " ENTROU EM SLEEP MODE (-50dBm). Migracao X2 forcada!"
                        : " RETORNOU DO MODO SLEEP (38dBm).")
              << std::endl;
}

void
VerifyConnectivityAudit(uint32_t nUes, uint32_t nGnbs)
{
    auto counts = ComputeUesPerGnb(nGnbs);
    std::cout << "\n==================== AUDITORIA DE CONECTIVIDADE (t="
              << std::fixed << std::setprecision(2) << Simulator::Now().GetSeconds()
              << "s) ====================" << std::endl;
    std::cout << "UEs com RRC ConnectionEstablished: " << g_ueImsiToCellId.size() << " / " << nUes
              << (g_ueImsiToCellId.size() == nUes ? " [100% CONECTADOS!]" : " [ATENCAO: FALTAM UEs!]")
              << std::endl;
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
    uint32_t nUes = 100;                        // 100 usuários
    uint32_t nGnbs = 10;                        // 10 antenas (gNBs)
    double sleepTime = 4.0;                     // Instante opcional caso sleepCount > 0
    uint32_t sleepCount = 0;                    // Sem SDN: todas as 10 antenas permanecem ativas (0 em Sleep)
    std::string bgRate = "300kbps";             // 300 kbps por nó
    double bgRateKbps = 300.0;
    double simTime = 16.0;                      // Duração alinhada ao Cenário SDN e ao trace H.264
    std::string traceFile = "st_akiyo_h264.st"; // Vídeo H.264 libx264 500k

    CommandLine cmd(__FILE__);
    cmd.AddValue("nUes", "Numero total de UEs na rede (padrao 100)", nUes);
    cmd.AddValue("nGnbs", "Numero de antenas gNB (padrao 10)", nGnbs);
    cmd.AddValue("sleepTime", "Instante para desligar gNBs (s)", sleepTime);
    cmd.AddValue("sleepCount", "Quantidade de gNBs desligadas estaticamente (padrao 6)", sleepCount);
    cmd.AddValue("bgRate", "Taxa por UE de background (padrao 300kbps)", bgRate);
    cmd.AddValue("simTime", "Tempo total de simulacao (s) (padrao 16.0)", simTime);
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
    if (sleepCount >= nGnbs)
    {
        sleepCount = nGnbs - 1;
    }
    bgRateKbps = DataRate(bgRate).GetBitRate() / 1000.0;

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

    // 1. Criar 10 gNBs e 100 UEs
    NodeContainer gnbNodes;
    gnbNodes.Create(nGnbs);

    NodeContainer ueNodes;
    ueNodes.Create(nUes);

    Ptr<Node> remoteHost = CreateObject<Node>();
    InternetStackHelper internet;
    internet.Install(remoteHost);

    // 2. Topologia Estádio de Futebol (Anel elíptico interno de 10 gNBs + Arquibancadas com 100 UEs)
    double gnbRingA = 65.0;
    double gnbRingB = 45.0;
    double standA = 120.0;
    double standB = 85.0;

    Ptr<ListPositionAllocator> gnbPos = CreateObject<ListPositionAllocator>();
    for (uint32_t i = 0; i < nGnbs; ++i)
    {
        double theta = (2.0 * M_PI * i) / nGnbs;
        double gx = gnbRingA * std::cos(theta);
        double gy = gnbRingB * std::sin(theta);
        gnbPos->Add(Vector(gx, gy, 18.0));
    }

    MobilityHelper gnbMobility;
    gnbMobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    gnbMobility.SetPositionAllocator(gnbPos);
    gnbMobility.Install(gnbNodes);

    // UE 0: cliente de vídeo móvel circulando pela arquibancada
    MobilityHelper ue0Mobility;
    ue0Mobility.SetMobilityModel("ns3::ConstantVelocityMobilityModel");
    ue0Mobility.Install(ueNodes.Get(0));
    ueNodes.Get(0)->GetObject<ConstantVelocityMobilityModel>()->SetPosition(Vector(105.0, 0.0, 2.5));
    ueNodes.Get(0)->GetObject<ConstantVelocityMobilityModel>()->SetVelocity(Vector(-2.0, 6.0, 0.0));

    // UEs 1..99 distribuídos heterogeneamente nas 10 arquibancadas do estádio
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
            double tierScale = 0.88 + 0.06 * (c % 4);
            double ux = standA * tierScale * std::cos(baseTheta + dTheta);
            double uy = standB * tierScale * std::sin(baseTheta + dTheta);
            double uz = 1.5 + 2.0 * (c % 4);
            ueNodes.Get(ueIdx)->GetObject<ConstantPositionMobilityModel>()->SetPosition(
                Vector(ux, uy, uz));
        }
    }

    // 3. 5G-LENA NR + EPC + Handover X2 + Escalonador OFDMA PF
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

    // CRÍTICO: Default gateway EPC em todos os UEs para alcancar remoteHost
    Ipv4StaticRoutingHelper routingHelper;
    Ipv4Address ueDefaultGw = epcHelper->GetUeDefaultGatewayAddress();
    for (uint32_t i = 0; i < nUes; ++i)
    {
        Ptr<Ipv4StaticRouting> ueStaticRouting =
            routingHelper.GetStaticRouting(ueNodes.Get(i)->GetObject<Ipv4>());
        ueStaticRouting->SetDefaultRoute(ueDefaultGw, 1);
    }

    nrHelper->AttachToClosestGnb(ueNetDev, gnbNetDev);

    // 4. Backhaul Tradicional SEM SDN: Fila FIFO única congestionável (Sem OpenFlow / Sem QoS)
    Ptr<Node> pgw = epcHelper->GetPgwNode();
    Ptr<Node> routerNode = CreateObject<Node>();
    internet.Install(routerNode);

    PointToPointHelper p2pBottleneck;
    p2pBottleneck.SetDeviceAttribute("DataRate", StringValue("25Mbps")); // Gargalo sob 100 UEs (30 Mbps)
    p2pBottleneck.SetChannelAttribute("Delay", StringValue("4ms"));
    p2pBottleneck.SetQueue("ns3::DropTailQueue<Packet>", "MaxSize", QueueSizeValue(QueueSize("30p")));

    NetDeviceContainer devRouterHost = p2pBottleneck.Install(routerNode, remoteHost);

    PointToPointHelper p2pCore;
    p2pCore.SetDeviceAttribute("DataRate", StringValue("1Gbps"));
    p2pCore.SetChannelAttribute("Delay", StringValue("1ms"));
    NetDeviceContainer devPgwRouter = p2pCore.Install(pgw, routerNode);

    Ipv4AddressHelper ipv4;
    ipv4.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer ifPgwRouter = ipv4.Assign(devPgwRouter);

    ipv4.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer ifRouterHost = ipv4.Assign(devRouterHost);

    Ipv4Address remoteHostIp = ifRouterHost.GetAddress(1);
    Ipv4Address pgwIp = ifPgwRouter.GetAddress(0);

    // Rotas estáticas usando o índice exato de cada interface
    uint32_t rhIfIdx = remoteHost->GetObject<Ipv4>()->GetInterfaceForDevice(devRouterHost.Get(1));
    routingHelper.GetStaticRouting(remoteHost->GetObject<Ipv4>())
        ->AddNetworkRouteTo(Ipv4Address("7.0.0.0"), Ipv4Mask("255.0.0.0"), ifRouterHost.GetAddress(0), rhIfIdx);

    uint32_t rtrToPgwIfIdx = routerNode->GetObject<Ipv4>()->GetInterfaceForDevice(devPgwRouter.Get(1));
    routingHelper.GetStaticRouting(routerNode->GetObject<Ipv4>())
        ->AddNetworkRouteTo(Ipv4Address("7.0.0.0"), Ipv4Mask("255.0.0.0"), pgwIp, rtrToPgwIfIdx);

    uint32_t pgwIfIdx = pgw->GetObject<Ipv4>()->GetInterfaceForDevice(devPgwRouter.Get(0));
    routingHelper.GetStaticRouting(pgw->GetObject<Ipv4>())
        ->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), ifPgwRouter.GetAddress(1), pgwIfIdx);

    // 5. EvalVid Streaming de Vídeo Downlink (Porta 4000)
    uint16_t videoPort = 4000;
    EvalvidServerHelper videoServer(videoPort);
    videoServer.SetAttribute("SenderTraceFilename", StringValue(traceFile));
    videoServer.SetAttribute("SenderDumpFilename", StringValue("sd_dl_baseline"));
    videoServer.SetAttribute("PacketPayload", UintegerValue(1014));
    ApplicationContainer serverApp = videoServer.Install(remoteHost);
    serverApp.Start(Seconds(0.8));
    serverApp.Stop(Seconds(simTime - 0.5));

    EvalvidClientHelper videoClient(remoteHostIp, videoPort);
    videoClient.SetAttribute("ReceiverDumpFilename", StringValue("rd_dl_baseline"));
    ApplicationContainer clientApp = videoClient.Install(ueNodes.Get(0));
    clientApp.Start(Seconds(1.0));
    clientApp.Stop(Seconds(simTime - 0.2));

    // 6. Tráfego de Fundo (99 UEs gerando 300 kbps cada)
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
        srcApp.Start(Seconds(1.20 + i * 0.005));
        srcApp.Stop(Seconds(simTime - 0.2));
    }

    Config::Connect("/NodeList/*/DeviceList/*/NrUeRrc/ConnectionEstablished",
                    MakeCallback(&NotifyConnectionEstablishedUe));
    Config::Connect("/NodeList/*/DeviceList/*/NrUeRrc/HandoverStart",
                    MakeCallback(&NotifyHandoverStartUe));
    Config::Connect("/NodeList/*/DeviceList/*/NrUeRrc/HandoverEndOk",
                    MakeCallback(&NotifyHandoverEndOkUe));

    // 7. Inicializar Consumo de Energia EARTH (10 antenas)
    g_gnbActiveState.assign(nGnbs, true);
    g_prbUtilization.assign(nGnbs, 0.30);
    double totalEnergyJoules = 0.0;

    Simulator::Schedule(Seconds(1.0),
                        &CalculateEnergyConsumption,
                        gnbNodes,
                        bgRateKbps,
                        std::ref(totalEnergyJoules),
                        simTime);

    Simulator::Schedule(Seconds(2.0), &VerifyConnectivityAudit, nUes, nGnbs);

    // Sem SDN: desliga sleepCount antenas estaticamente em t = sleepTime sem controle de MOS
    std::vector<uint32_t> staticSleepOrder = {0, 5, 1, 6, 2, 7, 3, 8, 4};
    for (uint32_t s = 0; s < sleepCount && s < staticSleepOrder.size(); ++s)
    {
        uint32_t targetGnb = staticSleepOrder[s];
        if (targetGnb < nGnbs)
        {
            Simulator::Schedule(Seconds(sleepTime), &TriggerGnbSleepAction, targetGnb, gnbNetDev, true);
        }
    }

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());

    std::cout << "\n==========================================================================" << std::endl;
    std::cout << " EXECUTANDO CENARIO 1: BASELINE (SEM GERENCIA SDN)" << std::endl;
    std::cout << " Backhaul: Tradicional (Fila FIFO 30p sem OpenFlow / Sem QoS)" << std::endl;
    std::cout << " Antenas: " << nGnbs << " gNBs (" << sleepCount << " entram em Sleep estatico em t="
              << sleepTime << "s)" << std::endl;
    std::cout << " Carga: " << nUes << " UEs (" << (nUes - 1) << " a " << bgRate << ") | SimTime: "
              << simTime << "s | Trace: " << traceFile << std::endl;
    std::cout << "==========================================================================\n" << std::endl;

    Simulator::Stop(Seconds(simTime));
    Simulator::Run();

    // 8. Relatório Final de Métricas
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

    for (const auto& kv : stats)
    {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(kv.first);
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
    }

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

    double baselineEnergy10Gnbs = (56.0 + 2.6 * 6.3 * 0.16) * nGnbs * (simTime - 1.0);
    double energySavedJoules = baselineEnergy10Gnbs - totalEnergyJoules;
    double energySavedPct =
        (baselineEnergy10Gnbs > 0) ? (energySavedJoules / baselineEnergy10Gnbs * 100.0) : 0.0;

    std::cout << "\n==================== RESULTADOS CENARIO 1 (SEM SDN) ====================" << std::endl;
    std::cout << "Conectividade RRC: " << g_ueImsiToCellId.size() << "/" << nUes
              << " UEs | Trafego Dados Recebido: " << totalDataConnected << "/" << nUes << " UEs" << std::endl;
    std::cout << "Antenas Finais Ativas: " << finalActiveGnbs << " / " << nGnbs
              << " (" << (nGnbs - finalActiveGnbs) << " em Sleep Mode)" << std::endl;
    std::cout << "Energia Total Consumida: " << std::fixed << std::setprecision(2) << totalEnergyJoules
              << " Joules (" << (totalEnergyJoules / 3600.0) << " Wh)" << std::endl;
    std::cout << "Economia Energetica: " << energySavedJoules << " J (" << std::setprecision(1)
              << energySavedPct << "% menor com Sleep)" << std::endl;
    std::cout << "Handovers X2 Realizados: " << g_handoverCount << std::endl;
    std::cout << "--- Metricas de QoS / QoE do Video (Tx=" << txPkts << " Rx=" << rxPkts << ") ---" << std::endl;
    std::cout << "Vazao Recebida: " << std::setprecision(3) << dlMbps << " Mbps" << std::endl;
    std::cout << "Atraso Medio: " << std::setprecision(2) << dlDelayMs << " ms | Jitter: " << dlJitterMs
              << " ms" << std::endl;
    std::cout << "Taxa de Perda de Pacotes: " << std::setprecision(2) << dlLossPct << " %" << std::endl;
    std::cout << "PSNR Estimado: " << std::setprecision(2) << estimatedPsnr << " dB (Limiar Minimo: 30 dB)"
              << std::endl;
    std::cout << "MOS Estimado: " << std::setprecision(2) << estimatedMos << " / 5.0 (Limiar Minimo: 3.0)"
              << std::endl;
    std::cout << "Diagnostico QoE: "
              << (estimatedMos > 3.0 ? "PRESERVADA" : "VIOLADA (Bufferbloat / Descarte FIFO sem SDN!)")
              << std::endl;
    std::cout << "========================================================================\n"
              << std::endl;

    Simulator::Destroy();
    return 0;
}
