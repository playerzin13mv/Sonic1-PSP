# Sonic 1 PSP

> Port de fã do Sonic 1 (versão 2013, Retro Engine) para PSP e PPSSPP, baseado na decompilação do RSDKv4.

## Status

Em desenvolvimento. As Fases 1 e 2 estão concluídas: o motor RSDKv4 já compila para PSP e gera um `EBOOT.PBP` que abre no PPSSPP. Agora estamos na Fase 3 (vídeo). O passo a passo e o que já foi feito estão no `ROADMAP.md`.

## O que é

Projeto de fã para rodar o Sonic 1 (remake de 2013) no PSP. A base é a decompilação do RSDKv4, em C++, adaptada ao PSPSDK. O resultado é um `EBOOT.PBP` que roda no PPSSPP e em um PSP real com custom firmware.

## Meta técnica

- Tela de 480x272 com cores de 16 bits (RGB565)
- CPU de 333 MHz
- RAM de 32 MB (PSP-1000) ou 64 MB (modelos slim)
- 60 FPS estáveis: primeiro no PPSSPP, depois no hardware real

## Estrutura planejada

```
Sonic1-PSP/
|-- .github/workflows/   build automática (pspdev)
|-- RSDKv4/              código da decompilação adaptado
|-- psp/                 backend do PSP (vídeo, áudio, controles)
|-- README.md
`-- ROADMAP.md
```

## Como compilar (planejado)

1. Suba o código no GitHub.
2. O GitHub Actions compila com a imagem Docker do pspdev.
3. Baixe o `EBOOT.PBP` na aba Actions (Artifacts).

## Como rodar

- PPSSPP: crie a pasta `PSP/GAME/Sonic1/` no Memory Stick do emulador e coloque nela o `EBOOT.PBP` e o seu `Data.rsdk`.
- PSP real (custom firmware): mesma estrutura em `ms0:/PSP/GAME/Sonic1/`.
- O caminho exato pode mudar durante o desenvolvimento.

## Problemas conhecidos

- O jogo fecha sozinho ao abrir (mensagem `sceKernelExitGame()` no PPSSPP), mesmo com o `Data.rsdk` ao lado do `EBOOT.PBP`. Em investigação.
- Para diagnosticar, o jogo grava `psp_boot.log` e `psp_stdout.log` na pasta dele.
- Os menus ainda não têm renderizador próprio para PSP. O build usa render de software porque o PSP não tem OpenGL.

## Aviso legal

Este projeto não inclui nenhum arquivo do jogo. Você precisa usar o `Data.rsdk` da sua própria cópia do Sonic 1 (2013). É um projeto de fã, sem fins lucrativos e sem ligação com a SEGA.

## Créditos

- Decompilação do RSDKv4: Rubberduckycooly e colaboradores
- Retro Engine e Sonic 1 (2013): Christian Whitehead e equipe, SEGA
- pspdev (PSPSDK) e PPSSPP
