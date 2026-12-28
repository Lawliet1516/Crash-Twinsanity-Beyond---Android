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
| Código do jogo e da plataforma compilando para Android arm64 | ✅ conferido com o NDK r29 (falta só conferir o vídeo com o FFmpeg) |
| SDL3, glslang e FFmpeg para Android | 🔧 em andamento ([android/deps.sh](android/deps.sh)) |
| Dados do jogo gerados a partir do disco e ligação do programa | ⬜ |
| App Android (tela, áudio, ciclo de vida) | ⬜ |
| Escolha da imagem do disco no celular | ⬜ |
| Controles na tela e controle físico | ⬜ |
| Imagem pelo Vulkan no celular | ⬜ |
| APK para testar | ⬜ |

Aparelho alvo dos testes: Snapdragon 7s Gen 2 (Adreno 710), Android 16.
A versão mínima planejada é o Android 9 (API 28).

## Compilar o que já existe

Precisa do Linux, do Android SDK com o NDK `29.0.14206865` e o CMake `3.31.6`.

```sh
sh android/deps.sh   # SDL3, glslang e FFmpeg para Android arm64
android/check.sh     # confere o código do jogo para Android (não precisa do disco)
```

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
