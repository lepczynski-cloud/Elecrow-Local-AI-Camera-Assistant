$ErrorActionPreference = 'Stop'

if (-not (Get-Command docker -ErrorAction SilentlyContinue)) {
    throw 'Docker is required. Install Docker Desktop or Docker Engine first.'
}

docker compose version | Out-Null
if ($LASTEXITCODE -ne 0) {
    throw 'The Docker Compose plugin is required.'
}

$runtimeRoot = if ($env:LOCALAI_HOME) {
    $env:LOCALAI_HOME
} elseif ($env:LOCALAPPDATA) {
    Join-Path $env:LOCALAPPDATA 'LocalDeskAI\LocalAI'
} else {
    Join-Path $HOME '.local\share\local-desk-ai\localai'
}

New-Item -ItemType Directory -Force -Path $runtimeRoot | Out-Null
$composeFile = Join-Path $runtimeRoot 'docker-compose.yaml'

if (-not (Test-Path -LiteralPath $composeFile)) {
    Write-Host 'Downloading the official LocalAI Compose file...'
    Invoke-WebRequest -UseBasicParsing `
        -Uri 'https://localai.io/install/docker-compose.yaml' `
        -OutFile $composeFile
} else {
    Write-Host "Using existing Compose file: $composeFile"
}

Push-Location $runtimeRoot
try {
    docker compose up -d
    if ($LASTEXITCODE -ne 0) {
        throw 'Docker Compose could not start LocalAI.'
    }
} finally {
    Pop-Location
}

Write-Host ''
Write-Host 'LocalAI startup requested.'
Write-Host 'Open http://localhost:8080 on the server to install models.'
Write-Host "Runtime directory: $runtimeRoot"
Write-Host 'For GPU support, stop the stack and edit the official Compose file as described in docs/LOCALAI_DOCKER_SETUP.md.'
