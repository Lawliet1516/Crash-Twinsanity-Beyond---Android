<div align="center">

<img src="docs/banner.png" alt="Crash Twinsanity Beyond" width="720">

# Crash Twinsanity Beyond

### O clássico do PlayStation 2 rodando nativo no Android. Sem emulador.

![Android 9+](https://img.shields.io/badge/Android-9%20ou%20mais%20novo-3DDC84?style=for-the-badge&logo=android&logoColor=white)
![ARM64](https://img.shields.io/badge/ARM64-nativo-FF7A1A?style=for-the-badge)
![Vulkan](https://img.shields.io/badge/Vulkan-gráficos-A32036?style=for-the-badge&logo=vulkan&logoColor=white)
![Status](https://img.shields.io/badge/status-em%20desenvolvimento-7A2BD6?style=for-the-badge)


<p align="center">
  <a href="https://discord.gg/8Ctd7RhV4"><img src="https://img.shields.io/badge/Discord-Comunidade-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord"></a>
  <a href="https://youtube.com/@realsregulus?si=rCC0uLo4D7mVIBLO"><img src="https://img.shields.io/badge/YouTube-%40realsregulus-FF0000?style=for-the-badge&logo=youtube&logoColor=white" alt="YouTube"></a>
</p>

[Recursos](#-recursos) · [Como jogar](#-como-jogar) · [Desempenho](#-desempenho) · [Próximos passos](#-próximos-passos) · [Compilar](#-compilar) · [Créditos](#-créditos)

<img src="docs/android/titulo.jpg" alt="A tela de título com o logo Crash Twinsanity Beyond sobre o mar" width="880">

</div>

> [!IMPORTANT]
> **Traga o seu próprio disco.** Nenhum arquivo do jogo está aqui nem vem com o app.
> Você precisa da imagem do seu disco europeu (PAL, **SLES-52568**).
> Pedidos de ISO ou de arquivos do jogo são fechados.

## 🌴 O que é

O código do jogo, reescrito em C++ por fãs, compilado direto para o processador do celular.
Não há emulador nem BIOS: o app lê as fases, as músicas e os vídeos do seu disco enquanto você joga.

<table>
<tr>
<td width="50%"><img src="docs/android/cachoeira.jpg" alt="A praia vista do alto"></td>
<td width="50%"><img src="docs/android/mar.jpg" alt="Crash e Aku Aku na beira do mar"></td>
</tr>
<tr>
<td colspan="2"><img src="docs/android/praia.jpg" alt="Crash correndo na praia, com os controles na tela"></td>
</tr>
<tr>
<td colspan="2"><img src="docs/android/barra-lateral.jpg" alt="A barra lateral de ajustes aberta dentro do jogo"></td>
</tr>
</table>

<div align="center"><sub>Fotos tiradas em um Redmi Note 13 Pro 5G.</sub></div>

## ✨ Recursos

**🎮 Controles**
- Controles na tela redesenhados. Você muda a posição, o tamanho e a opacidade de cada peça.
- Analógico fixo ou que aparece onde o dedo toca, e câmera arrastando o dedo.
- Controle Bluetooth: o jogo passa para o último que você usou, e os botões da tela somem sozinhos.

**🖼️ Gráficos**
- Resolução interna de 1x a 8x a do PlayStation 2.
- Perfis Economia, Equilibrado, Qualidade e Ultra, escolhidos pela GPU do aparelho.
- Suavização de bordas, filtro de texturas, distância de visão e pacotes de texturas do PCSX2.
- Tela em 4:3 original, 16:9, 21:9, cheia ou esticada.

**⚡ Desempenho**
- Limite de 30, 40, 45 ou 60 quadros, sem mudar a velocidade do jogo.
- Pulo de quadros automático ou fixo.
- Contador de FPS.

**🧰 Launcher**
- Importa a sua ISO, ou extrai de um `.zip`.
- Os mesmos ajustes numa **barra lateral dentro do jogo**, valendo na hora.
- Logs num `.zip`, para salvar ou enviar quando algo der errado.

**🥭 Extras do jogo, todos opcionais**
- Pular cenas, vidas infinitas, pulo duplo, sombra no ar, câmera automática, escolha de fases, cronômetro e correções de defeitos do original.

## 📱 Como jogar

> [!NOTE]
> Ainda não há APK publicado. Por enquanto é preciso [compilar](#-compilar).

1. Instale o APK e abra o **Crash Twinsanity Beyond**.
2. Permita o acesso aos arquivos, para o app ler o seu disco sem copiá-lo.
3. Se a ISO estiver na pasta Download, o app a encontra sozinho. Senão, toque em **IMPORTAR ISO**.
4. Toque em **JOGAR**.

Dentro do jogo, toque em **≡** no alto da tela, ou no **voltar** do Android, para abrir os ajustes.

**Você precisa de:** Android 9 ou mais novo, processador ARM64, GPU com Vulkan e uns 2,5 GB livres para a imagem do disco.

## 📊 Desempenho

| Aparelho | GPU | Onde | Ajuste | Resultado |
| --- | --- | --- | --- | --- |
| Redmi Note 13 Pro 5G | Adreno 710 | Praia | 2x | 47 FPS em média |

Os perfis de GPU ainda são estimativas: só um aparelho foi medido, e **nenhum com Mali**.
Testou em outro celular? Conte numa [issue](../../issues), com o log que o Launcher gera.

## 🧪 Em teste

Atualizado em 28/12/2026. Já está programado e em teste no aparelho; o código entra aqui depois de conferido.

<img src="docs/android/menu-previa.jpg" alt="Prévia do menu novo: opções e saves em placas de madeira, com o logo no alto" width="880">

<sub>Prévia do menu novo, feita no computador com telas de teste.</sub>

**Visual e som**
- [x] **BEYOND** junto do logo 3D na tela de título
- [ ] Menus novos em placas de madeira animadas, no lugar das rodelas azuis
- [ ] Voz na entrada do logo
- [ ] Contador de FPS maior e fora do canto

**Desempenho** (ganho ainda não medido)
- [ ] Chamadas do Vulkan em uma linha de execução própria
- [ ] Texturas criadas uma vez só, sem níveis que o jogo não usa
- [ ] Memória de vídeo liberada: as texturas de fases antigas ficavam guardadas para sempre
- [ ] Linhas pesadas mantidas nos núcleos rápidos

**Defeitos do jogo original**, na opção "Correções"
- [ ] Mecha-Bandicoot: o tiro carregado ficava parado no ar para sempre quando você saía do lugar
- [ ] Perseguição da morsa: girar atravessava a parede que devia pegar você
- [ ] N. Tropy e N. Brio: o gelo não caía se você pousasse girando
- [ ] N. Tropy em pose de T ao entrar e ao se levantar
- [ ] A mão da Nina presa nas gárgulas
- [ ] Colisão: personagem esmagado com um toque leve, e objetos presos uns nos outros

## 🚀 Próximos passos

- [x] Jogo rodando nativo, com som, vídeos e Vulkan
- [x] Launcher, controles na tela e Bluetooth
- [x] Barra lateral de ajustes dentro do jogo
- [ ] Medição em aparelhos com Mali
- [ ] Primeiro APK para baixar
- [ ] Teste de fases novas

## 🔧 Compilar

<details>
<summary><b>Passo a passo no Linux</b></summary>

Você precisa de:

- Android SDK com o NDK `29.0.14206865` e o CMake `3.31.6`;
- JDK 17 ou mais novo e Python 3;
- o [toolchain do ps2dev](https://github.com/ps2dev/ps2dev/releases/tag/latest), extraído em `build/native/deps/ps2/` ou apontado por `PS2DEV`;
- a imagem do seu disco PAL.

```sh
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt

# O programa do seu disco, separado em partes
.venv/bin/python native/tools/iso_extract.py "seu-disco.iso" SLES_525.68
.venv/bin/python tools/split.py

# SDL3, glslang e FFmpeg para Android, depois o jogo e o APK
sh android/deps.sh
android/build.sh
```

O APK sai em `android/app/build/outputs/apk/debug/`.

</details>

<details>
<summary><b>Onde fica cada coisa</b></summary>

| Pasta | O que tem |
| --- | --- |
| `android/` | O app: Launcher, controles na tela, barra lateral e scripts de compilação |
| `src/game/` | O código do jogo, da descompilação |
| `src/platform/native/` | O que substitui o PlayStation 2: gráficos, som, controles, disco |
| `native/` | A documentação e as ferramentas do porte para PC, em inglês |

</details>

## 💛 Créditos

Este projeto é um fork e só existe por causa do trabalho destas pessoas:

| Quem | O quê |
| --- | --- |
| [Smartkin](https://github.com/Smartkin/twinsanity-reversed) | A descompilação do jogo em C++ |
| [HAB3X](https://github.com/HAB3X/Crash-Twinsanity-Mac) | O porte nativo para Mac |
| [GioPixelGH](https://github.com/GioPixelGH/Crash-Twinsanity-Windows) | O porte para Windows e Linux, o Vulkan e a maior parte dos extras |
| [Lawliet1516](https://github.com/Lawliet1516) | O porte para Android |

Também usa SDL 3, FFmpeg, glslang, SMAA e as fontes Luckiest Guy e Fredoka. As licenças estão em [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## 📜 Licença

As mudanças feitas sobre o código importado são [MIT](LICENSE). A descompilação e o porte para Mac foram publicados sem licença, e os direitos continuam com os autores.

Crash Twinsanity e Crash Bandicoot são marcas da Activision. PlayStation é marca da Sony Interactive Entertainment.
Este é um projeto de fã, sem vínculo com nenhuma delas.
