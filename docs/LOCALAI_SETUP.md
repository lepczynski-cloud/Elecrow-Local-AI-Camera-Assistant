# LocalAI backend setup

The easiest backend for this camera is one official LocalAI container. It provides compatible endpoints for text chat, image understanding, speech-to-text and text-to-speech, so this repository does not need to include or maintain a separate AI server.

The same LocalAI instance can serve multiple cameras, CrowPanel assistants and other compatible clients. Devices may select different models from the same server. They still share the host CPU, RAM and GPU memory, so concurrent requests can increase latency or exhaust resources.

This setup is only an example. The device can also connect to another OpenAI-compatible service already running on your local network, or to the optional signed compatibility gateway described in [COMPATIBILITY_GATEWAY.md](COMPATIBILITY_GATEWAY.md).

## 1. Start the official LocalAI container

The recommended quick start uses the Compose file published by the LocalAI project:

```bash
curl -fsSL https://localai.io/install/docker-compose.yaml -o docker-compose.yaml
docker compose up -d
```

Open the LocalAI interface after the container starts:

```text
http://SERVER_LAN_IP:8080
```

The official Compose file uses persistent volumes for models, backends, configuration and application data. Recreating or updating the container therefore does not remove the installed models.

The quick start uses the moving `latest` tag. That is convenient for a first installation. After validating the setup, pin a tested LocalAI version or image digest when reproducible upgrades are more important than automatically receiving the newest release.

### Select the image for your hardware

The downloaded Compose file uses the CPU image by default. Change its `image:` value when another official image better matches the host:

| Hardware | Official image |
| --- | --- |
| CPU only | `localai/localai:latest` |
| NVIDIA GPU, CUDA 12 | `localai/localai:latest-gpu-nvidia-cuda-12` |
| NVIDIA GPU, CUDA 13 | `localai/localai:latest-gpu-nvidia-cuda-13` |
| AMD GPU, ROCm | `localai/localai:latest-gpu-hipblas` |
| Intel GPU | `localai/localai:latest-gpu-intel` |
| Vulkan | `localai/localai:latest-gpu-vulkan` |

Use images published by the LocalAI project. Do not replace them with similarly named images from unknown publishers.

Official references:

- <https://localai.io/docs/start/quickstart/>
- <https://localai.io/docs/start/install/containers/>
- <https://github.com/mudler/LocalAI>


## Shared backend for several devices

One LocalAI host can be reused by this camera and the CrowPanel assistant. Install each required model once, then configure every device with the same private server IP and port. Each device stores its own optional API key and selected model IDs.

The clients do not need identical hardware or identical model selections. For example, the camera can use `moondream2-20250414` for vision while a panel uses only a text model. The limitation is the server capacity, not the ESP32 type. Vision, STT and TTS models may all compete for the same RAM or VRAM. When several devices are active at once, use smaller models, warm them before use, stagger requests or split heavy workloads across separate LocalAI instances.

Do not expose a shared LocalAI endpoint directly to the public internet. Keep it on a trusted LAN or a deliberately configured IoT VLAN.

## 2. Install models in LocalAI

Open **Models** in the LocalAI web interface and install the functions you want to use.

A small starting configuration is:

| Camera setting | Example LocalAI model | Purpose |
| --- | --- | --- |
| Chat model | `gemma-4-e2b-it-qat-q4_0` | General questions without an image |
| Vision model | `moondream2-20250414` | Questions about a confirmed camera frame |
| Speech-to-text model | `whisper-1` | Voice transcription |
| English TTS model | `pocket-tts` | Lightweight spoken answers |
| English TTS voices | `eponine` / `alba` | Playful / Neutral Pocket TTS voices |
| Optional expressive English TTS | `qwen3-tts-cpp-1.7b-voicedesign` | Original style instructions |
| Polish TTS model | `piper-pl_PL-gosia-medium-crispasr` or manual `piper-pl-gosia` | Neutral Polish speaker, separately installed |

The model identifiers entered in the camera portal must exactly match the identifiers installed in LocalAI.

`moondream2-20250414` is a compact vision model. Use a dedicated chat model for general questions. The Gemma example above is also documented in the official LocalAI quickstart; choose the quantization that fits your hardware. One multimodal model can fill both roles if it supports text and images. Existing v0.8.0 settings retain the previous model for both roles after updating. Existing 0.8.1+ installations keep their separately selected IDs. Fresh installations default to the Gemma chat and Moondream vision examples above. If you already installed `gemma-4-e2b-it` for a CrowPanel, enter that exact model ID in the camera Chat field rather than downloading a duplicate model.

The LocalAI browser chat page may enable agent tools or MCP by default. Their schemas consume context, especially with a small 2K-token vision model. The camera uses direct `/v1/chat/completions` requests with no agent tools. A context error in the browser chat therefore does not automatically mean the camera API is broken. Use a larger-context chat model or turn off tools in the browser chat; do not increase the configured context beyond what a model supports.

### English and Polish

The existing `pocket-tts` model can be shared by both English profiles. Use `eponine` for Vivi (Playful) and `alba` for Neutral. Both are built-in voice IDs, not additional models. Test each voice on the camera. The text personality is independent of the acoustic voice: Pocket TTS is a lightweight fixed voice, not an acting or voice-design model.

For a more expressive, original female English voice, install `qwen3-tts-cpp-1.7b-voicedesign` from the LocalAI model gallery, if supported by your installed LocalAI version and host. In the camera Setup AP select this exact ID for **Playful English TTS model**, set **Playful English voice** to `default`, and leave Neutral on `pocket-tts` / `alba`. The firmware supplies an original style description for VoiceDesign; it does not supply or clone anyone's recording. This is a larger optional model and may be slower, particularly on first load. Test it before enabling automatic remarks. Return to `pocket-tts` / `eponine` (or try `azelma`) at any time. See the [official LocalAI TTS documentation](https://localai.io/docs/models/capabilities/audio/text-to-audio/).

#### More expressive Vivi

Pocket TTS has fixed speaker presets. Changing the firmware's personality prompt alone does not reliably change their timbre or acting. For a more flirtatious, less solemn delivery, audition `azelma` and `cosette` in the same `pocket-tts` model, or use the optional English VoiceDesign model. Keep Neutral on `pocket-tts` / `alba`. Existing English model and voice selections are retained.

For VoiceDesign, install `qwen3-tts-cpp-1.7b-voicedesign` in LocalAI first. In the camera Setup AP set **Playful English TTS model** to that exact ID and **Playful English voice** to `default`; save and select Playful and English. Tap **Test selected voice** in Voice & profile. The camera requests an original adult female voice with a lightly husky, alluring timbre, an audible mischievous smile, a melodic mid-register, coquettish teasing, and lively conversational timing. Version 0.9.2 emphasizes intimate, lively, smiling delivery and expressive short reactions instead of a slow narrator-like voice. Existing custom descriptions take priority; clear the optional field and save to hear the updated built-in design. In Setup AP, **Optional Playful English voice description (VoiceDesign)** can override the default with up to 900 bytes of instructions. Leave it empty to use the current firmware description. Test the same sentence in LocalAI before saving an override. The setting is stored locally and does not change Neutral or Polish. Style instructions are sent for English Vivi on instruction-capable models; fixed-voice backends may ignore them. The Pocket TTS request retains its fixed speaker without style instructions. VoiceDesign can vary in delivery and may take longer to synthesize. Test the same short sentence in LocalAI Text to Speech with the Instructions field before choosing a model. This is an original voice design, not an attempt to copy a recording or a specific performer.

To compare on a PC before changing the camera, use a short identical sentence with each voice. For example, on Windows PowerShell (add the Authorization header described below if you enabled an API key):

```powershell
foreach ($voice in @('eponine', 'azelma', 'cosette')) {
    $body = @{
        model = 'pocket-tts'
        voice = $voice
        input = 'Oh, hello there. You certainly know which buttons to push.'
        response_format = 'wav'
    } | ConvertTo-Json
    Invoke-WebRequest -Uri 'http://localhost:8080/v1/audio/speech' `
        -Method Post -ContentType 'application/json' -Body $body -OutFile "$voice.wav"
}
```

Listen to the three files and enter the preferred ID in Setup AP. VoiceDesign is optional and uses the same server. To return to the existing fast setup, select `pocket-tts` with your preferred voice ID.

#### Keep a consistent original voice

If VoiceDesign produces a voice you like but varies between requests, try designing an original synthetic voice once and saving that result as a reusable profile. In LocalAI Text to Speech, generate several versions of a short natural English sentence using VoiceDesign and the desired description. Save only a synthesized sample you created yourself, not a recording of someone else's voice. On LocalAI versions with the Voice Library, open **Add-ons > Voice > Library**, create a profile with your chosen WAV and its transcript, then select a compatible Base model (for example `qwen3-tts-cpp-0.6b-base-q4`, if available) and copy the actual profile reference (`localai://voice-profiles/...`). Enter that model's installed ID and the exact profile reference as the Playful English voice in Setup AP. Test on the PC first. VoiceDesign itself is not a reference-audio backend. A supported Base model or Pocket TTS may preserve the chosen voice identity more consistently; it does not guarantee identical delivery or lower latency. Do not change working settings until the new combination is tested. See the [LocalAI Voice Library documentation](https://localai.io/docs/models/capabilities/audio/text-to-audio/#voice-library).

#### Conversation latency

Vivi normally answers in one short spoken sentence (preferably 8–18 words), with longer responses available by saying “Tell me more” or accepting an offer of detail. A single WAV avoids the repeated synthesis gap for most responses; the firmware retains the 2 MiB audio limit and uses larger bounded chunks for exceptional long answers. It does not stream partially generated audio or support voice-only barge-in. One previous bounded text exchange is sent as ordinary user/assistant messages for direct LocalAI voice chat during the active session. It is not retained on the device after the session ends, and old photos/audio are not resent. Current time and optional current weather are handled by dedicated device functions, not chat inference.


Polish STT, chat and TTS are separate stages. For natural Polish speech, try the optional `omnivoice-cpp` (or `omnivoice-cpp-hq`) gallery model with Polish voice `default`. Keep the old Gosia as a fallback you can select manually. Setup AP also accepts an optional Polish-only chat model; a blank value preserves the existing shared chat model. See the Polish instructions below. A Polish chat request uses dedicated Polish instructions; if the model returns unmistakably English prose, the camera makes one bounded attempt to translate it with the configured chat model. This heuristic does not guarantee every output is Polish. Pocket TTS does not list Polish as supported; use a separate Polish speaker. Polish always uses the neutral personality, without the English Vivi reply bank. The default example ID is now `piper-pl_PL-gosia-medium-crispasr` (if present in your LocalAI gallery) and voice `default`. Older manually configured `piper-pl-gosia` is also supported. The firmware and Setup AP discovery match the three known Gosia IDs (including the old misspelling) if the configured one is absent and the other is listed. An exact installed model name is authoritative; a gallery entry is not proof of installation or inference readiness. No model is downloaded by the camera.

First try the gallery model you already installed. In LocalAI's own Text to Speech page select that model and generate a short Polish sentence. Check the installed API ID and test the API from the LocalAI host (add Authorization if required):

```powershell
(Invoke-RestMethod 'http://localhost:8080/v1/models').data.id
$body = @{
    model = 'piper-pl_PL-gosia-medium-crispasr' # replace with the exact listed ID
    input = 'Cześć. Czy teraz dobrze mnie słychać?'
    language = 'pl'
    response_format = 'wav'
} | ConvertTo-Json
# Explicit UTF-8 also works with Windows PowerShell 5.1.
Invoke-WebRequest -Uri 'http://localhost:8080/v1/audio/speech' `
    -Method Post -ContentType 'application/json; charset=utf-8' `
    -Body ([System.Text.Encoding]::UTF8.GetBytes($body)) -OutFile 'polish-test.wav'
```

If the model is listed but this request fails, inspect the LocalAI backend error and logs (CrispASR or Piper, as appropriate). A backend/model 404 is not a missing HTTP endpoint; the camera now preserves the actual error. Do not start a second server or reinstall models blindly. If the file plays correctly on your PC, use the same exact ID in Setup AP **Polish TTS model**, **Polish voice = default** (no `voice` override). Press Save, restart, select Polish, and use **Test selected voice**. If the gallery model is unavailable for your version, the following manual configuration is an alternative.

#### Install a Polish Piper voice

The example below uses [Gosia medium from the Piper voice repository, v1.0.0](https://huggingface.co/rhasspy/piper-voices/tree/v1.0.0/pl/pl_PL/gosia/medium). The older version is selected for compatibility with existing Piper backends. Its [model card](https://huggingface.co/rhasspy/piper-voices/blob/v1.0.0/pl/pl_PL/gosia/medium/MODEL_CARD) describes the training data license. This is a single-speaker Polish voice, not a voice clone. It should provide proper Polish pronunciation; expression is more limited than in a voice-design model.

1. In your existing LocalAI web UI, open the model import page and import the following YAML (if your version supports YAML import). Alternatively save the YAML as `piper-pl-gosia.yaml` in the existing persistent LocalAI models directory, normally mounted at `/models`, and place both files from the URLs in that same directory. Restart LocalAI if needed to load the configuration. The Piper backend must be available for your host; check LocalAI logs if it cannot load. Do not start a second container or replace your existing models volume.

```yaml
name: piper-pl-gosia
backend: piper
parameters:
  model: pl_PL-gosia-medium.onnx
download_files:
  - filename: pl_PL-gosia-medium.onnx
    uri: https://huggingface.co/rhasspy/piper-voices/resolve/v1.0.0/pl/pl_PL/gosia/medium/pl_PL-gosia-medium.onnx
  - filename: pl_PL-gosia-medium.onnx.json
    uri: https://huggingface.co/rhasspy/piper-voices/resolve/v1.0.0/pl/pl_PL/gosia/medium/pl_PL-gosia-medium.onnx.json
```

2. Confirm `piper-pl-gosia` appears in `/v1/models`. Test the API first. Example for a server on the same computer (add a Bearer authorization header if configured):

```bash
curl -fsS http://localhost:8080/v1/audio/speech \
  -H 'Content-Type: application/json' \
  -d '{"model":"piper-pl-gosia","input":"Cześć. Jestem Vivi, twoja lokalna asystentka.","language":"pl","response_format":"wav"}' \
  -o polish-test.wav
```

Play the downloaded WAV file on your computer. On Windows PowerShell, save it using `Invoke-WebRequest` with `-OutFile` (see the speech test below), or use `curl.exe`. The `default` speaker selection omits the `voice` field in the camera request.

3. In Setup AP, set **Polish TTS model** to `piper-pl-gosia` (only if this exact manual alias was installed) and **Polish voice** to `default`. Save, then select **Polish** and test the selected voice. English settings remain unchanged.

### Konfiguracja po polsku

**Wersja 0.9.5: naturalniejszy głos i osobny czat.** Jeżeli Gosia brzmi zbyt mechanicznie, w istniejącym LocalAI wybierz w galerii `omnivoice-cpp` (albo `omnivoice-cpp-hq`, jeśli masz wystarczająco pamięci i chcesz porównać jakość). OmniVoice obsługuje polski ([lista języków](https://github.com/k2-fsa/OmniVoice/blob/master/docs/languages.md)), a LocalAI udostępnia jego [syntezę i projektowanie głosu](https://localai.io/docs/models/capabilities/audio/text-to-audio/#omnivoice). Nie trzeba dodawać kontenera. Zainstaluj model, poczekaj na zakończenie instalacji, w Setup AP wybierz **Detect LocalAI / load models**, ustaw **Polish TTS model** na dokładny identyfikator z listy (np. `omnivoice-cpp`) i **Polish voice = default**. Kamera przekaże neutralny kobiecy opis `female young soft` i stały seed `42`; niestety sama nazwa ani seed nie gwarantują identycznej barwy ani przyjemnego brzmienia. Odsłuchaj **Test selected voice**. Dotychczasowy Gosia pozostaje dostępny i nie jest zamieniany automatycznie. Angielski Pocket TTS/Qwen3 VoiceDesign pozostaje bez zmian. Qwen3-TTS i angielski Pocket TTS nie mają oficjalnej obsługi polskiego.

Przykład bezpośredniego testu nowego modelu (PowerShell; dodaj nagłówek Authorization, jeśli jest wymagany):

```powershell
$body = @{
    model = 'omnivoice-cpp'
    input = 'Cześć, tu Vivi. Jak minął ci dzień? Chętnie z tobą porozmawiam.'
    language = 'pl'
    instructions = 'female young soft'
    params = @{ seed = '42' }
    response_format = 'wav'
} | ConvertTo-Json -Depth 5
Invoke-WebRequest -Uri 'http://localhost:8080/v1/audio/speech' `
    -Method Post -ContentType 'application/json; charset=utf-8' `
    -Body ([System.Text.Encoding]::UTF8.GetBytes($body)) -OutFile 'polish-omnivoice.wav'
```

Jeśli sama odpowiedź tekstowa jest nienaturalna, w Setup AP ustaw opcjonalne pole **Polish chat model**. Najpierw przetestuj dotychczasową Gemmę z nową, krótszą instrukcją. Alternatywą jest `qwen_qwen3-4b-instruct-2507` (o ile dokładnie taki model znajduje się w galerii i `/v1/models`) lub model trenowany po polsku, np. [Bielik-4.5B-v3.0-Instruct](https://huggingface.co/speakleash/Bielik-4.5B-v3.0-Instruct), po poprawnym zainstalowaniu i skonfigurowaniu w LocalAI. Puste pole używa dotychczasowego modelu Chat. Zmiany polskiego modelu czatu wykonuj w Setup AP; dotykowy wybór Chat jest w polskim trybie zablokowany, aby nie zmienić modelu angielskiego. Vision nadal korzysta z istniejącego modelu obrazu. Dodatkowy model zajmuje pamięć serwera, więc jeśli przerwy rosną, sprawdź obciążenie i przeładowywanie modeli przed instalowaniem kolejnych.

Polska ścieżka czeka po odtworzeniu mowy co najmniej 2,2 sekundy, a automatyczny kolejny odsłuch wymaga utrzymanej aktywności głosowej. Gdy firmware wykryje echo, powtarzający się transkrypt, powtórzenie komendy czasu/pogody po odczytaniu lub typowy artefakt ciszy, wyłącza mikrofon zamiast odpowiadać ponownie. Dotknij **Ask again**, aby celowo ponowić pytanie. Jest to heurystyka, nie pełne usuwanie echa akustycznego; cicha mowa może wymagać powtórzenia. Jeśli problem nadal występuje, na czas diagnostyki wyłącz Continuous conversation (włączenie przywraca rozmowę ciągłą w obu językach). Przy błędzie sprawdź, czy dotyczy STT, Chat/Vision czy PL TTS; dokładny model oraz odpowiedź HTTP są dostępne w logach szeregowym i LocalAI. Nie zmieniaj działających angielskich profili.


**Alternatywa Piper:** oficjalny identyfikator Gosia to `piper-pl_PL-gosia-medium-crispasr` (z fragmentem `_PL`). Sprawdź go w [oficjalnej galerii LocalAI](https://github.com/mudler/LocalAI/blob/master/gallery/index.yaml) oraz w `/v1/models`. Kamera rozpoznaje także wcześniejszą błędną nazwę `piper-pl-gosia-medium-crispasr` i ręczny alias `piper-pl-gosia`; dokładna zainstalowana nazwa ma pierwszeństwo. Polskie żądanie TTS przekazuje `language: pl`. Jeżeli model nie jest widoczny, przed syntezą urządzenie ponownie sprawdza listę modeli. Ustaw `default` jako głos (bez nadpisywania głośnika w Gosia). Nie zmieniaj angielskich profili. Oficjalny `whisper-1` jest wielojęzyczny; nie używaj wariantów Whisper `.en` do języka polskiego. Jeżeli nadal występuje błąd, najpierw użyj **Test selected voice** i testu WAV powyżej, a następnie sprawdź komunikat HTTP i logi LocalAI. Nie trzeba instalować nowego kontenera.


1. W Setup AP ustaw **LocalAI direct**, adres IP serwera oraz port (zwykle `8080`). Wybierz dokładne identyfikatory modeli z listy `/v1/models`. Jeśli panel korzysta już z `gemma-4-e2b-it`, kamera może używać tego samego modelu do czatu. Model do obrazów musi obsługiwać vision.
2. Wybierz `whisper-1` dla STT. Jeśli zainstalowałeś `piper-pl_PL-gosia-medium-crispasr`, sprawdź jego dokładny identyfikator przez `/v1/models` i wygeneruj krótki polski WAV w LocalAI. W Setup AP kliknij **Detect LocalAI / load models**, wybierz ten identyfikator w polu **Polish TTS model**, ustaw **Polish voice = default**, zapisz konfigurację i wybierz **Polish**. Trzy znane identyfikatory Gosia (w tym poprzednia błędna nazwa) są dopasowywane do listy zainstalowanych modeli. Jeśli sam LocalAI nie generuje WAV, sprawdź logi backendu CrispASR/Piper. Ręczna instalacja aliasu `piper-pl-gosia` jest alternatywą, nie dodatkowym wymaganiem (patrz [instrukcja Piper](#install-a-polish-piper-voice)). Do czasu naprawy TTS można wyłączyć **Spoken replies**; kamera, STT i tekst nadal działają.
3. Polski ma tylko neutralny styl i jeden ustawiony polski głos. Przełączenie na angielski przywraca zapamiętany wybór Playful lub Neutral. Neutralny angielski to `pocket-tts` / `alba`. Jeżeli chcesz bardziej zalotny, ekspresyjny głos Vivi, wybierz `qwen3-tts-cpp-1.7b-voicedesign` jako **Playful English TTS model**, głos `default`. Firmware 0.9.2 wysyła instrukcję bardziej zalotnej, aksamitnej i ekspresyjnej intonacji. Jeżeli masz własny zapisany opis, usuń jego zawartość i zapisz ustawienia, aby przetestować nowy domyślny styl. W Setup AP pole **Optional Playful English voice description (VoiceDesign)** pozwala wpisać własny opis (do 900 bajtów); puste pole przywraca domyślną instrukcję. Pocket TTS ma gotowe głosy i może ignorować styl. VoiceDesign nie obsługuje polskiego i może działać wolniej. Nie zmieniaj działających angielskich ustawień, jeśli nie jest to potrzebne.
4. **Auto remarks** w Voice & profile włącza lub wyłącza powitanie po starcie i okazjonalne reakcje angielskiej Vivi na ustawienia, światło oraz podgląd kamery. Kamera wykrywa dłuższe bardzo ciemne klatki lokalnie, bez wysyłania ich do modelu. Ciemny pokój może również wywołać komentarz. Automatyczne komunikaty nie uruchamiają mikrofonu, nie odtwarzają się przy wyciszeniu i mogą zostać pominięte, gdy urządzenie jest zajęte lub TTS jest niedostępny. Wyłącz Auto remarks, jeśli zależy Ci na szybkiej obsłudze menu. Każda kategoria tekstów ma oddzielną losową kolejkę bez powtórek aż do wyczerpania puli. Powitania angielskiej Vivi i neutralne polskie mają historię zapisywaną w NVS; pozostałe kolejki są w RAM. Neutralny angielski nie przechowuje pełnej puli żartów.
5. Po około 20 sekundach ciszy kamera wyłącza mikrofon. Poprzednia odpowiedź pozostaje widoczna, a przy włączonym i działającym TTS urządzenie odczytuje krótkie pożegnanie. **Ask again** wznawia rozmowę; na starcie urządzenie nie nasłuchuje automatycznie. Przy dłuższej odpowiedzi kamera odczytuje kolejne fragmenty, a nasłuch włącza dopiero po zakończeniu głosu. **Interrupt** lub BOOT w trakcie odtwarzania przerywa głos i po krótkim potwierdzeniu oddaje Ci kolejkę. **Back** kończy rozmowę. Mikrofon jest zamknięty w czasie odtwarzania, więc przerwanie samym głosem nie jest obsługiwane. Gdy TTS zawiedzie, kamera zachowuje tekst i wstrzymuje nasłuch.

Jeżeli odpowiedź się nie pojawia, sprawdź dokładny model czatu i logi LocalAI. Od wersji 0.8.4 kamera ogranicza rozumowanie na poziomie pojedynczego zapytania (bez zmiany ustawień wspólnego serwera), używa 768 tokenów i ponawia tylko pustą odpowiedź z oznaką wyczerpania limitu lub samego rozumowania, maksymalnie raz z 1536 tokenami. Tekst pojawia się przed syntezą głosu. W 0.8.9 standardowa odpowiedź jest krótka i zwykle generowana jako pojedynczy WAV; dłuższą można uzyskać poleceniem „powiedz mi więcej”. W aktywnej rozmowie z LocalAI kamera pamięta w RAM ostatnią wymianę tekstów; nie zapisuje historii na flash. Wyjątkowo długie odpowiedzi nadal są dzielone i mogą mieć przerwy. Ręczny **Network > Check services** wykonuje próbę czatu tylko wtedy, gdy poprzednia generacja się nie udała, a model jest na liście. Nie ukrywa błędu przez samo odświeżenie listy. W logach USB (`115200`) porównaj `[latency] STT ready`, `assistant text ready` i `TTS chunk ready`. W LocalAI sprawdź obciążenie GPU (`nvidia-smi`), logi i ustawienia Models in memory / Max active backends. Jeśli serwer przeładowuje model przy każdym STT, chat i TTS, opóźnienie może wynikać z wymiany modeli. Nie ustawiaj na ślepo limitu ani nie wyłączaj ochrony pamięci: sprawdź rzeczywiste użycie VRAM. [Oficjalne wskazówki LocalAI](https://localai.io/docs/administration/troubleshooting/).

## 3. Optional API key

LocalAI can be used without an API key on a trusted isolated LAN, but an API key is recommended when other clients can access the network.

When LocalAI is configured with a key, enter the same value in the camera portal. The device sends it as:

```text
Authorization: Bearer YOUR_KEY
```

Do not expose LocalAI port `8080` directly to the internet. This firmware is intended to connect to a private IPv4 address on the local network.

## 4. Configure the camera

1. Start the camera. The setup AP remains off, including on the first boot.
2. Tap **Setup AP** on Home, or hold the BOOT button for five seconds.
3. Join the AP shown on the display. Its default name is `Local-Vision-XXXX` and its default Wi-Fi password is `localvision`.
4. Open `http://192.168.4.1`.
5. Log in with `admin / admin`, unless the administrator password was changed earlier. Keeping `admin` is allowed, although changing it is safer.
6. Select **LocalAI direct**.
7. Enter the private IPv4 address of the computer running LocalAI. Do not use `127.0.0.1` or `localhost`, because those values would point back to the camera itself.
8. Leave the port at `8080`, unless the container was published on a different port.
9. Enter the API key only when one is configured on the server. Blank keeps a saved key for the same direct endpoint; changing the address or port requires entering the key again. Select **Remove the saved LocalAI API key** to clear it.
10. Tap **Detect LocalAI / load models**. This request is made by the camera over its saved Wi-Fi connection, not by the browser or a remote service. On success, the form selects LocalAI direct and displays the installed model IDs for each role. Choose models by their capabilities; the list does not prove that inference or a particular modality works.
11. If Wi-Fi is not yet connected, enter the exact IDs manually, save and reopen the portal after connecting. Choose the supported voice name and optionally edit the device name and AP name.
12. Select **Save and restart**. Open **Settings > Network + health > Check services** to check Wi-Fi, API, Chat, Vision, STT and TTS independently. Normal updates preserve these settings.

The camera and the LocalAI host must be able to reach each other. Guest Wi-Fi and client-isolation settings often block communication between devices even when both devices have internet access.

The setup AP closes automatically after five minutes. Swipe upward on the camera while the AP screen is visible to close it immediately and return to Home.

## 5. API routes used by the camera

Direct LocalAI mode uses these LocalAI/OpenAI-compatible routes:

- `GET /v1/models` (model discovery and connection check)
- `POST /v1/chat/completions`
- `POST /v1/audio/transcriptions`
- `POST /v1/audio/speech`

The device converts a confirmed RGB565 camera frame to JPEG in memory and includes it in a vision request. A frame is not sent merely because the preview is open.

## 6. Use an existing local server

LocalAI is not mandatory. A server already running on the LAN can be used when it provides compatible behavior for:

- `/v1/chat/completions`, including image input for visual questions;
- `/v1/audio/transcriptions` for recorded questions;
- `/v1/audio/speech` returning WAV audio for spoken answers;
- `/v1/models` returning an OpenAI-style `data` array of model IDs for discovery and connection checks.

`/readyz` is an optional manual LocalAI diagnostic; the camera no longer requires it.

Enter its private IPv4 address, port, model names and optional Bearer key in the portal.

Existing installations that use the project-specific signed API can select **Existing Local Vision compatibility gateway** instead. Its interface is documented in [COMPATIBILITY_GATEWAY.md](COMPATIBILITY_GATEWAY.md). No server source code or container definition is bundled with this device repository.

## 7. Updating LocalAI

With the official Compose setup:

```bash
docker compose pull
docker compose up -d
```

Persistent volumes retain models and LocalAI data. Review LocalAI release notes before major updates, especially when using GPU-specific images or custom models.

## 8. Troubleshooting

- **Gateway HTTP 404**: the legacy compatibility mode is selected, but LocalAI does not implement that signed gateway health route. Open Setup AP, select LocalAI direct (or use Detect LocalAI / load models), then save. The camera does not downgrade signed/TLS gateway connections automatically.
- **API connection failed**: open `http://SERVER_IP:8080/v1/models` from another LAN device. Then run discovery in Setup AP to verify the route from the camera itself. Check the camera LAN IP and the actual server IP, including their subnets. If discovery fails, read the reported HTTP status or network error.
- **HTTP 200 / model missing**: the API is accessible, but the specified identifier is absent. Choose an installed model from the discovery list. Model status means listed, not that the backend is loaded or capable of the requested task.
- **401/403**: use the API key configured in LocalAI, or clear a stale saved key when authentication is disabled.
- **Camera works but voice does not**: verify the STT model for recording/transcription. For spoken answers, check **Spoken replies**, volume, the TTS model and supported voice. Vision and text output do not require TTS.
- **No Polish spoken answer**: verify the exact case-sensitive Gosia ID (`piper-pl_PL-gosia-medium-crispasr`) in `/v1/models`, set Polish voice to `default`, and run the Polish WAV test above. The English Pocket TTS/VoiceDesign settings need not be changed.
- **No network route**: disable client isolation for the relevant private network, or place both devices on a LAN where local clients may communicate.
- **Slow response or read timeout**: the camera allows up to 60 seconds of HTTP read inactivity for inference; a cold model may take longer. Warm up each model with one request from LocalAI first, use a smaller quantized model or a supported GPU image and verify GPU access. Direct chat and vision requests use `max_tokens: 768` and per-request `metadata.enable_thinking: "false"` (supported by compatible LocalAI backends). A valid empty final answer with `finish_reason: length` or reasoning evidence is retried once with 1536 tokens; HTTP failures are not blindly retried and reasoning is not spoken. Text is displayed before the separate TTS call. On serial, `[latency] STT`, `[latency] assistant text` and `[latency] TTS` timings help isolate a slow stage. HTTP inference and TTS remain synchronous; speed depends on model, CPU/GPU, cold loading and shared server workload.
- **Context window too small in the LocalAI web chat**: disable unnecessary agent tools/MCP or select a suitable text chat model. The camera uses the simpler API, not the agent chat session.
- **Speech errors**: check the returned endpoint and status. If TTS fails, text output can still work. `alba` and `eponine` are Pocket TTS voices, not additional models to install.
- **Setup AP still visible**: wait up to five minutes, swipe upward on the device, or restart the camera.

### Direct API checks (optional)

Use the same installed model IDs as the camera. Replace the example address with the actual LAN address; add an Authorization header only when LocalAI requires a key.

```bash
curl -i http://SERVER_IP:8080/v1/models
curl -i http://SERVER_IP:8080/readyz
curl http://SERVER_IP:8080/v1/chat/completions \
  -H 'Content-Type: application/json' \
  -d '{"model":"gemma-4-e2b-it-qat-q4_0","messages":[{"role":"user","content":"Say hello in one sentence."}],"max_tokens":768,"stream":false,"metadata":{"enable_thinking":"false"}}'
curl http://SERVER_IP:8080/v1/audio/speech \
  -H 'Content-Type: application/json' \
  -d '{"model":"pocket-tts","voice":"alba","input":"Hello from Local Vision.","response_format":"wav"}' \
  -o speech.wav
```

A successful chat reply confirms that the selected model accepts text inference. It does not confirm vision, STT or TTS support. Check `docker compose logs -f --tail=50` while pressing Check services or using the assistant; the direct API check sends `GET /v1/models`, not `/api/v1/health`.

Official documentation: [chat API](https://localai.io/docs/models/capabilities/text/), [vision](https://localai.io/docs/models/capabilities/vision/), [audio](https://localai.io/docs/models/capabilities/audio/), [agent chats](https://localai.io/docs/features/chats/).


## Diagnose speech output

1. Set the camera's language to English for Pocket TTS. Check the volume under **Controls**, then open **Settings > Assistant > Voice & behavior > Voice & profile**.
2. Tap **Test speaker (tone)**. It exercises local I2S playback and the amplifier without a network or TTS model. A success message only confirms that audio was sent to the speaker path. If inaudible, verify the physical speaker connection and read the serial log (`115200`, `[audio] output ... peak=...`).
3. Enable **Spoken replies**, select a profile and tap **Test selected voice**. A tone that works while the voice fails points to TTS, the returned WAV, or the selected voice. Read the error on screen and the LocalAI logs.
4. From the LocalAI host, test the same endpoint (PowerShell):

```powershell
$body = @{model='pocket-tts'; input='Hello. This is a voice test.'; voice='alba'; response_format='wav'} | ConvertTo-Json
Invoke-WebRequest -Uri 'http://localhost:8080/v1/audio/speech' -Method Post -ContentType 'application/json' -Body $body -OutFile 'test.wav'
```

If authentication is enabled, include `-Headers @{Authorization="Bearer $env:LOCALAI_API_KEY"}` with your own key in that environment variable. Play `test.wav` locally. Repeat with `voice='eponine'` if needed. No separate TTS container is required. Run `docker compose logs --tail=100` from the directory of your existing LocalAI Compose stack.

The camera accepts bounded mono/stereo PCM16/24/32 and float32 WAV at 8-48 kHz, with compatible WAVE_FORMAT_EXTENSIBLE support. On HTTP 404 or 405 it tries LocalAI's legacy `/tts` route once. A successful model-list response alone does not establish that synthesis or playback works.

**Po polsku:** Najpierw przetestuj lokalny dźwięk (**Test speaker (tone)**), następnie syntezę mowy (**Test selected voice**). Jeśli oba profile milczą, sprawdź komunikat na ekranie, logi LocalAI oraz plik WAV zapisany powyższym poleceniem. Pocket TTS w tym przykładzie jest angielski; polski głos wymaga osobnego, zgodnego modelu TTS i właściwych identyfikatorów głosów. Ulubione modele czatu i obrazu dodasz w lokalnym portalu Setup AP. Po zapisaniu ustawień przełączasz je dotykiem na ekranie Models & setup, bez restartu i bez zmiany serwera.

## Clock, weather and interactive mode

In Setup AP, keep the default `CET-1CEST,M3.5.0,M10.5.0/3` for Poland. The device reads the HTTP Date of the configured local server; its clock must be correct. If unavailable, enter an optional LAN NTP host or `pool.ntp.org` (public internet). No valid clock means an explicit error, not a guessed time.

Enable weather explicitly, then enter a location label and decimal latitude/longitude (example: Poznan, `52.4064`, `16.9252`). The device contacts Open-Meteo over verified HTTPS, caches current conditions for five minutes and uses local weather comments. Only configured coordinates are sent. Current conditions are model estimates, not sensor readings. Forecasts and other locations are not supported. The free public API is for non-commercial use; see [terms](https://open-meteo.com/en/terms).

Po polsku: w Setup AP pozostaw domyślną strefę CET/CEST dla Polski. Godzina pochodzi z nagłówka Date lokalnego serwera lub opcjonalnego NTP. Jeżeli serwer nie podaje daty, wpisz adres lokalnego NTP albo `pool.ntp.org` (wymaga internetu). Aby włączyć pogodę, zaznacz opcję Weather i wpisz nazwę miejscowości oraz współrzędne dziesiętne, np. Poznań 52.4064, 16.9252. Pogoda jest domyślnie wyłączona, dotyczy tylko zapisanej miejscowości i aktualnych warunków z Open-Meteo; kamera nie przesyła zdjęć ani nagrań do tego API. Angielska Vivi dodaje żartobliwe komentarze. Conversation offers pozwala wyłączyć dodatkowe zaproszenia Yes/No. Gra Quick Touch jest po angielsku. Przy pierwszym uruchomieniu z włączonym Speech kamera automatycznie przygotuje 28 krótkich nagrań przez LocalAI i zapisze je na urządzeniu. Kolejne gry odtwarzają gotowe nagrania z pamięci flash, bez serwera i bez piszczenia. Jeżeli pamięć flash nie jest dostępna, nagrania mogą pozostać tylko w RAM. Zmiana modelu lub głosu wymaga przygotowania nowej puli.


### Quick Touch voice cache (0.9.2)

No new backend or model is required. With Speech enabled, Start game automatically fills missing clips using the current English Playful or Neutral voice. Allow the initial preparation to finish, or tap to pause and resume later. Valid WAVs are stored on the existing `storage` partition, with a bounded PSRAM fallback if the filesystem is unavailable. The device does not format nonblank unknown data. Later games can run with Wi-Fi off, using the touchscreen; saying a command still needs STT. If the game menu reports a voice error, test the selected voice in **Settings > Assistant > Voice & behavior > Voice & profile**, check the exact model and LocalAI logs, then tap Start to retry. With speech off, the game is silent. The selected model and speaker are unchanged. The new original VoiceDesign description applies when no custom description is saved. The old game clips are regenerated once; preparation may take longer than in 0.9.1. Independent shuffled pools retain their history in RAM across games, but not across power cycles.
