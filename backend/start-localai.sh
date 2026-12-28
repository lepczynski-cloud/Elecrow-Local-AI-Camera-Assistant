#!/usr/bin/env sh
set -eu

if ! command -v docker >/dev/null 2>&1; then
  echo "Docker is required. Install Docker Engine or Docker Desktop first." >&2
  exit 1
fi

if ! docker compose version >/dev/null 2>&1; then
  echo "The Docker Compose plugin is required." >&2
  exit 1
fi

if ! command -v curl >/dev/null 2>&1; then
  echo "curl is required to download the official LocalAI Compose file." >&2
  exit 1
fi

LOCALAI_HOME=${LOCALAI_HOME:-"$HOME/.local/share/local-desk-ai/localai"}
COMPOSE_FILE="$LOCALAI_HOME/docker-compose.yaml"
mkdir -p "$LOCALAI_HOME"

if [ ! -f "$COMPOSE_FILE" ]; then
  echo "Downloading the official LocalAI Compose file..."
  curl -fsSL https://localai.io/install/docker-compose.yaml -o "$COMPOSE_FILE"
else
  echo "Using existing Compose file: $COMPOSE_FILE"
fi

cd "$LOCALAI_HOME"
docker compose up -d

echo
echo "LocalAI startup requested."
echo "Open http://localhost:8080 on the server to install models."
echo "Runtime directory: $LOCALAI_HOME"
echo "For GPU support, stop the stack and edit the official Compose file as described in docs/LOCALAI_DOCKER_SETUP.md."
