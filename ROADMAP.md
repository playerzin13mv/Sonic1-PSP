# Roadmap — Sonic 1 PSP

Progresso: **13 de 36 passos (36%)** — atualizado em 29/11/2026

Marque `[x]` quando um passo for concluído.

## Fase 0 — Preparação (5/5)

- [x] Escolher o caminho: decomp RSDKv4
- [x] Montar README e Roadmap
- [x] Criar o repositório no GitHub
- [x] Trazer o código do RSDKv4-Decompilation para o repositório
- [x] Separar o Data.rsdk do Sonic 1 (2013) da sua cópia, sem subir no repositório

## Fase 1 — Build no GitHub Actions (3/3)

- [x] Criar o workflow com a imagem Docker do pspdev
- [x] Compilar um "hello world" de PSP e gerar o EBOOT.PBP
- [x] Testar o hello world no PPSSPP

## Fase 2 — Compilar o RSDKv4 para PSP (4/4)

- [x] Criar o toolchain/CMake para PSP
- [x] Resolver as dependências (SDL2 do pspdev, ogg/vorbis)
- [x] Desativar o que não precisa (vídeo de intro, mods, rede)
- [x] Build completa sem erros, gerando o EBOOT.PBP

## Fase 3 — Vídeo (1/8)

- [x] Colocar o Data.rsdk na pasta do jogo
- [ ] Confirmar que o motor encontra e abre o Data.rsdk
- [ ] Criar log em arquivo para diagnosticar (o PSP não tem console)
- [ ] Descobrir e corrigir por que o jogo fecha sozinho ao abrir
- [ ] Tela em 480x272 inicializando sem fechar o jogo
- [ ] Framebuffer em 16 bits (RGB565)
- [ ] Mostrar a tela de título
- [ ] Decidir como desenhar os menus sem OpenGL (render de software ou sceGu)

## Fase 4 — Controles (0/3)

- [ ] Mapear D-pad e analógico
- [ ] Mapear X, O, Quadrado, Triângulo, Start e Select
- [ ] Navegar pelos menus

## Fase 5 — Áudio (0/3)

- [ ] Efeitos sonoros (SFX)
- [ ] Música (Ogg) sem travar
- [ ] Ajustar taxa/qualidade se pesar na CPU

## Fase 6 — Jogo rodando (0/4)

- [ ] Carregar o Data.rsdk do Memory Stick
- [ ] Entrar em Green Hill Zone
- [ ] Jogar uma fase inteira sem crash
- [ ] Salvar o progresso (save data)

## Fase 7 — Otimização (0/3)

- [ ] Reduzir o uso de RAM para caber em 32 MB
- [ ] Chegar em 60 FPS no PPSSPP
- [ ] Testar em PSP real (custom firmware)

## Fase 8 — Release (0/3)

- [ ] Revisar README e créditos
- [ ] Publicar a release (só o EBOOT.PBP, sem assets)
- [ ] Abrir issues para os bugs que sobrarem

## Pontos de atenção

- Antes de mexer no código, vale conferir se alguém já fez um port do RSDKv4 para PSP, para aproveitar o que existir.
- RAM: o RSDKv4 reserva buffers grandes. No PSP-1000 será preciso reduzi-los.
- Áudio: decodificar Ogg pode pesar nos 333 MHz. Plano B: baixar a qualidade ou a taxa das músicas.
- SDL2 no pspdev: confirmar o que está disponível. Se faltar algo, usar o sceGu direto.
- Nunca subir o Data.rsdk nem outros arquivos do jogo para o repositório.
