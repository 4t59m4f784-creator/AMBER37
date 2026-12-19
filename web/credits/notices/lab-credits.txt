# Créditos / Credits

## Desenvolvimento com IA

O SMKSYNTH foi desenvolvido com uso de IA. Marcus Padrini definiu os objetivos e o fluxo de performance, orientou o trabalho, selecionou os sons, criou os cinco patterns e realizou os testes e a aprovação no instrumento. O ChatGPT, da OpenAI, contribuiu com propostas e soluções técnicas e gerou e revisou código das adaptações, ferramentas web, documentação e materiais gráficos sob sua orientação. As engines e os componentes de origem pertencem aos autores creditados abaixo. O projeto é independente e não tem vínculo ou endosso da OpenAI.

## AI-assisted development

SMKSYNTH was developed using AI. Marcus Padrini defined the goals and performance workflow, directed the work, selected the sounds, created the five patterns, and performed hardware testing and approval. ChatGPT, by OpenAI, contributed technical proposals and solutions and generated and revised code for the adaptations, web tools, documentation and graphics under his direction. The underlying engines and components are the work of the authors credited below. This independent project is not affiliated with or endorsed by OpenAI.

## Projetos de origem / Upstream projects

| Contribuição | Autoria / projeto |
|---|---|
| Synth ANALOG e base OberVave | [zvenson / OberVave](https://github.com/zvenson/obervave) e colaboradores |
| Origem da SUPER / Supersaw origin: detune offsets and curve | [3dSam / Clipper](https://github.com/isod89/clipper-fm1), after Felucca; Clipper references Adam Szabo’s JP-8000 analysis |
| Interação ENDLESS (protótipo E1), com implementação e interface próprias / Interaction inspiration, original implementation and UI | [OP-1 Endless / teenage engineering](https://teenage.engineering/guides/op-1/original/sequencers) |
| DRUM-X | [Juan Ignacio Antonucci / JIANT](https://github.com/juanjiant-bit/JIANT) e colaboradores |
| Plataforma Felucca | Leo Kuroshita / Hügelton Instruments |
| Dinghy | zvenson |
| SLOOP | isod89 e colaboradores |
| Port SMK-37 e ferramentas | M. Geisler / genkigenki e colaboradores |
| Direção do projeto, fluxo de performance, seleção de favoritos, cinco patterns e validação no instrumento / Project direction, performance workflow, favourites, five patterns and hardware validation | Marcus Padrini |
| Propostas técnicas, geração e revisão de código das adaptações e ferramentas, documentação e materiais gráficos, sob orientação de Marcus / Technical proposals, code generation and review for adaptations and tools, documentation and graphics, under Marcus’s direction | ChatGPT / OpenAI (assistência de IA / AI assistance) |

[LICENSING.md](LICENSING.md) preserva os avisos originais, referências e licenças de componentes. Não há samples de terceiros ou firmware oficial M‑VAVE redistribuído.

## MIDI TRS/USB — 1.1.0

SMK-37 UART1 TX hardware driver adapted from `nzimas/tonitor-smk37/firmware/hal/smk_uart_tx.h` (blob `90497ba274eedf4985eeae2d8b46684d8b91903b`), credited there to M. Geisler (genkigenki/makkuro), from the SLOOP SMK37 branch. GPL-3.0-only. MIDI part routing, ownership ledger and transport integration are SMKSYNTH adaptations.

DC1 experimental dual-core transport: Juan Ignacio Antonucci (JIANT), GPL-3.0-only, pinned `da8baa1eed7c4e75f1ed9bcf433797b3aeace107`. The transport's startup/fault containment builds on Melodee (keremimo) and fm1-x0x (charlesvestal). DRUM-X transactional snapshots, scheduling and diagnostics are SMKSYNTH adaptations. No clock change or Jazzy load governor is included.

## Amber 37 R70 · controlador do SMK-37 Pro

O modo controlador vem do [SMKSYNTH](https://github.com/4t59m4f784-creator/SMKSYNTH/tree/646125d66eb83f9ede89b0a6d2d0cc42137597ee). O mapeamento inclui convenções adaptadas de Snoop37/smk_daw.h de M. Geisler. O código mantém os avisos de origem. O Amber adapta as transições de modo, o acesso às fontes, o painel e a proteção dos setores de memória. Ver [créditos](notices/SMKSYNTH/CREDITS.md) e [licenças](notices/SMKSYNTH/LICENSING.md) da referência.

A compilação usa as pilhas próprias de rádio de [fm1-base](https://github.com/charlesvestal/fm1-base/tree/1842e0b8ba8210474712ef7a00f8c50e0c84411a) e [Felucca BSP](https://github.com/hugelton/felucca-bsp/tree/bf64799aec26bf617eefb67b8515357ba3b5d503). Ver [NOTICE](notices/fm1-base/NOTICE), [licenças](notices/fm1-base/LICENSING.md) e [BSP](notices/fm1-base/bsp/LICENSING.md). Os avisos dos projetos de origem cobrem também módulos que não integram o Amber. A preparação de distribuição pública deve incluir os fontes correspondentes e conferir as condições de redistribuição dos componentes do SDK.
