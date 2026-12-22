# Tout se lance d'ici. « make » affiche la liste.

.DEFAULT_GOAL := aide
COMPOSE := docker compose
PORT := $(or $(shell sed -n "s/^BB_PORT=//p" .env 2>/dev/null),8080)

aide:
	@grep -E '^[a-z-]+:.*## ' $(MAKEFILE_LIST) | sed -E 's/:.*## /|/' | awk -F'|' '{ printf "  make %-10s %s\n", $$1, $$2 }'

env: .env ## crée .env avec des secrets tirés au hasard
.env:
	@sed -e "s/^POSTGRES_PASSWORD=.*/POSTGRES_PASSWORD=$$(openssl rand -hex 16)/" \
	     -e "s/^BB_BOT_TOKEN=.*/BB_BOT_TOKEN=$$(openssl rand -hex 16)/" .env.example > .env
	@echo ".env créé"

up: .env ## lance la base, le serveur et deux bots
	$(COMPOSE) up -d --build --wait

down: ## arrête tout, sans perdre les données
	$(COMPOSE) down

logs: ## suit le journal du serveur
	$(COMPOSE) logs -f server

play: ## joue dans le terminal
	$(COMPOSE) exec server blockbeast

demo: ## ajoute quatre joueurs, leurs cartes et leurs combats
	python3 tools/demo.py 127.0.0.1 $(PORT)

client: ## joue avec l'interface graphique (Java 21 et Maven)
	cd client && mvn -q compile exec:java

test: ## tous les tests, dans des conteneurs
	docker build -t blockbeast-tests -f server/tests/Dockerfile .
	docker run --rm --security-opt seccomp=unconfined blockbeast-tests
	docker run --rm -v "$(CURDIR):/src:ro" maven:3.9-eclipse-temurin-21 \
		sh -c "cp -r /src /work && cd /work/client && mvn -q -B verify"

cards: ## redessine les cartes et le SQL depuis data/cards.json
	python3 tools/gen_card_art.py
	python3 tools/gen_card_ansi.py
	python3 tools/gen_cards_sql.py

.PHONY: aide env up down logs play demo client test cards
