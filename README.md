<div align="center">

<img src="docs/banner.png" alt="Crash Twinsanity Beyond" width="100%">

# Crash Twinsanity Beyond — Android

**Crash Twinsanity (PlayStation 2) rodando nativo no Android, sem emulador.**

![Status](https://img.shields.io/badge/status-em%20desenvolvimento-orange?style=flat-square)
![Plataforma](https://img.shields.io/badge/plataforma-Android%20arm64-blue?style=flat-square)

</div>

> [!IMPORTANT]
> **Ainda não há APK jogável.** O porte está no começo.
>
> **Nenhum arquivo do jogo está aqui.** Você precisa da imagem do seu próprio disco PAL (SLES-52568).
> Não peça ISO nem arquivos do jogo: esses pedidos são fechados.

## Andamento

| Etapa | Estado |
| --- | --- |
| Código do jogo e bibliotecas (SDL3, glslang, FFmpeg) para Android arm64 | ✅ |
| Dados do jogo gerados a partir do disco e ligação do programa | ✅ |
| APK com escolha do disco, controles na tela e Vulkan | ✅ compila e instala |
| Teste no celular (imagem, som, controles, desempenho) | 🔧 próximo passo |

Aparelho alvo dos testes: Snapdragon 7s Gen 2 (Adreno 710), Android 16.
A versão mínima planejada é o Android 9 (API 28).

## Compilar

Precisa do Linux, do Android SDK (NDK `29.0.14206865`, CMake `3.31.6`), de um JDK 17 ou mais novo, do Python 3 e do [toolchain do ps2dev](https://github.com/ps2dev/ps2dev/releases/tag/latest) extraído em `build/native/deps/ps2/` (ou apontado por `PS2DEV`).

```sh
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt
.venv/bin/python native/tools/iso_extract.py "seu-disco.iso" SLES_525.68
.venv/bin/python tools/split.py
sh android/deps.sh     # SDL3, glslang e FFmpeg para Android
android/build.sh       # o jogo e o APK
```

O APK sai em `android/app/build/outputs/apk/debug/`. Ele contém código gerado a partir do seu disco: **é para uso próprio, não distribua**.

## De onde vem

Este é um fork de [Crash Twinsanity for Windows](https://github.com/GioPixelGH/Crash-Twinsanity-Windows), de GioPixelGH, que roda no Windows e no Linux. Ele existe graças a:

- [Smartkin](https://github.com/Smartkin/twinsanity-reversed): a descompilação do jogo inteiro em C++;
- [HAB3X](https://github.com/HAB3X/Crash-Twinsanity-Mac): o porte nativo para Mac;
- [GioPixelGH](https://github.com/GioPixelGH/Crash-Twinsanity-Windows): o porte para Windows e Linux, os 60 fps e o renderizador Vulkan.

A documentação deles continua em [native/](native/) e [README_DECOMP.md](README_DECOMP.md).

## Licença

As mudanças do porte são MIT (veja [LICENSE](LICENSE) e [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).

Crash Twinsanity e Crash Bandicoot são marcas da Activision. PlayStation é marca da Sony Interactive Entertainment.
Projeto de fã, sem vínculo nem endosso de nenhuma delas.
