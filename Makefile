.PHONY: build run dev clean pipeline experiment help

help: ## Mostra esta ajuda
	@echo ""
	@echo "  ns3-5g-sdn-video — Comandos disponíveis"
	@echo "  ════════════════════════════════════════════"
	@echo ""
	@echo "  make build        Constrói a imagem Docker (runtime)"
	@echo "  make build-dev    Constrói a imagem Docker (desenvolvimento)"
	@echo "  make run          Abre shell interativo no container"
	@echo "  make dev          Abre shell no container de dev (com compilador)"
	@echo "  make pipeline     Executa pipeline completo EvalVid"
	@echo "  make experiment   Executa experimento PBR H.264"
	@echo "  make tema4        Executa experimento Tema 4 (Energia vs QoE 100 UEs)"
	@echo "  make clean        Remove containers e imagens locais"
	@echo ""

build: ## Constrói imagem runtime
	docker compose build ns3-sim

build-dev: ## Constrói imagem de desenvolvimento
	docker compose build ns3-dev

run: build ## Shell interativo (runtime)
	docker compose run --rm ns3-sim bash

dev: build-dev ## Shell interativo (dev, com compilador)
	docker compose run --rm ns3-dev bash

pipeline: build ## Executa pipeline EvalVid completo
	docker compose run --rm ns3-sim ./run_pipeline.sh

experiment: build ## Executa experimento PBR H.264
	docker compose run --rm ns3-sim ./run_pbr_h264_experiment.sh

tema4: build ## Executa experimento Tema 4 (Energia vs QoE)
	./run_energy_qoe_experiment.sh

energy: build ## Executa experimento Tema 4 (Energia EARTH vs QoE)
	./run_energy_qoe_experiment.sh

baseline: ## Executa individualmente o Cenário 1 (Sem SDN / Baseline)
	docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-baseline --traceFile=st_akiyo_h264.st"

sdn: ## Executa individualmente o Cenário 2 (Com SDN / OpenFlow 1.3)
	docker compose run --rm ns3-sim ./ns3 run "sdn-5g-energy-sdn --traceFile=st_akiyo_h264.st"

plots: ## Gera todos os gráficos analíticos (barras e séries temporais de linhas)
	python3 plot_tema4_results.py
	python3 plot_tema4_temporal_analysis.py

clean: ## Remove containers e imagens
	docker compose down --rmi local -v
