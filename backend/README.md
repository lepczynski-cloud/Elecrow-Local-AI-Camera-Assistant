# LocalAI backend helper

The firmware no longer includes a custom Python server. These optional helpers download the current official LocalAI Docker Compose file and start it in a runtime directory outside the repository.

Windows PowerShell:

```powershell
.\backend\start-localai.ps1
```

Linux or macOS:

```bash
./backend/start-localai.sh
```

The default runtime locations are:

- Windows: `%LOCALAPPDATA%\LocalDeskAI\LocalAI`
- Linux/macOS: `~/.local/share/local-desk-ai/localai`

Set `LOCALAI_HOME` before running a helper to choose another directory.

The helper downloads the Compose file only when it is missing. This avoids silently replacing a working local configuration. Review [the complete Docker guide](../docs/LOCALAI_DOCKER_SETUP.md) before selecting a GPU image, adding authentication or upgrading LocalAI.
