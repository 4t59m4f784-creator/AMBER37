# Quem fez o Amber 37

**Marcus Padrini** definiu o instrumento, o fluxo de performance e a direção musical. Criou e ajustou os 64 timbres, escolheu os oito favoritos, tocou as revisões de bancada e avaliou os resultados. O trabalho com ChatGPT e Codex, da OpenAI, incluiu código e revisão, automação MIDI e de áudio, análise espectral, documentação, imagens conceituais e ferramentas web.

## Código e ferramentas de origem

- [swtdr34mz · KONSEQUENT 37](https://github.com/swtdr34mz-afk/Konsequent-37) — núcleo de síntese, ponto de partida C10. O Amber desenvolveu uma voz própria sobre essa base, com calibração, expressão, sequenciador, armazenamento e controles adaptados.
- [SMKSYNTH](https://github.com/4t59m4f784-creator/SMKSYNTH/tree/646125d66eb83f9ede89b0a6d2d0cc42137597ee) — plataforma, efeitos e controlador MIDI. Convenções de mapeamento de Snoop37 por M. Geisler. [Créditos do projeto](notices/SMKSYNTH/CREDITS.md).
- [zvenson · OberVave](https://github.com/zvenson/obervave) e [Dinghy](https://github.com/zvenson/dinghy), [Leo Kuroshita / Hügelton Instruments · Felucca](https://github.com/hugelton/Felucca), [isod89 e colaboradores · SLOOP](https://github.com/isod89/sloop-fm1) — plataforma embarcada, interface e infraestrutura de atualização. Contribuições históricas documentadas nos [avisos originais](notices/lab-licensing.md).
- [M. Geisler / GenkiGenki](https://genkigenki.github.io/smk37/) e colaboradores — suporte SMK e ferramentas de instalação. O leitor de pacotes e o protocolo MIDI web derivam de [genkigenki/smk37](https://github.com/genkigenki/smk37/tree/bf94853f7f28cdecfae044057962fa9a2821b773), com atribuições nos fontes. O instalador Amber acrescenta seleção restrita por identidade, verificação de pacote e controle de retomada.
- [charlesvestal e colaboradores · fm1-base](https://github.com/charlesvestal/fm1-base/tree/1842e0b8ba8210474712ef7a00f8c50e0c84411a) e [Felucca BSP](https://github.com/hugelton/felucca-bsp/tree/bf64799aec26bf617eefb67b8515357ba3b5d503) — rádio e suporte de hardware. [Detalhes](notices/fm1-base/CREDITS.md).
- JieLi — ferramentas pi32v2 e componentes do [SDK AC79](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK). Terminus — glifos do display, com empacotamento próprio.
- A tabela MIDI usa como referência a [documentação pública do Sub 37](https://cdn.inmusicbrands.com/Moog/BackOffice/SUB_37_MANUAL_v1.1_0.pdf#page=52). Os dados de cada comando do Amber vêm das tabelas do firmware.

As gravações comparam instrumentos físicos. Para os exemplos de escuta, os efeitos do Amber foram desativados, os níveis ajustados e a interferência de fundo da referência reduzida. Os gráficos usam as capturas originais. Não se reivindica equivalência integral entre instrumentos.

## Indicador de bateria do FM-1

Desde a F26, o FM-1 usa o canal de bateria da plataforma e os limiares de 531, 561 e 591 com margem de quatro unidades documentados no [fm1-base de Charles Vestal e colaboradores](https://github.com/charlesvestal/fm1-base/blob/1842e0b8ba8210474712ef7a00f8c50e0c84411a/device/plat_fm1.c#L45-L64). O nível exibido é aproximado.

## USB MIDI Host · Beta 4

O SMK-37 e o FM-1 usam uma adaptação do suporte USB Host do felucca-bsp, baseado no [Melodee](https://github.com/keremimo/melodee/tree/e9eab97a5bd93c7e2f38bca7aae5006e59f21148). Adrien Tibi (Recursive Field Instruments) desenvolveu a enumeração, a entrada e a análise de descritores. Kerem Kilic (Ellic Studio) contribuiu com a saída MIDI, validação dos endpoints e recuperação de conexão. A camada de hardware inclui trabalho de Leo Kuroshita (Hügelton Instruments). O Amber adapta esse código ao painel, ao transporte e aos filtros de notas dos dois modelos. Veja as revisões e os termos do port no [NOTICE](NOTICE).
