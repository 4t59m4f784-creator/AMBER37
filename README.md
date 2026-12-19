# Amber 37 · Beta 1

![Amber 37, ilustração conceitual do teclado branco em nogueira](web/assets/estudio.png)

**Sintetizador virtual analógico inspirado no som e na expressividade do Moog Sub 37.** Firmware independente de Marcus Padrini para M-VAVE SMK-37 Pro, SMK-37 Elite e FM-1.

[**Site em português**](https://4t59m4f784-creator.github.io/AMBER37/) · [English](https://4t59m4f784-creator.github.io/AMBER37/en.html) · [Español](https://4t59m4f784-creator.github.io/AMBER37/es.html)

[**Toque o Amber 37**](https://4t59m4f784-creator.github.io/AMBER37/simulator/?lang=pt) · [Librarian](https://4t59m4f784-creator.github.io/AMBER37/librarian/?lang=pt) · [Instalador](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=pt) · [Manual](https://4t59m4f784-creator.github.io/AMBER37/manual/?lang=pt) · [Mapa MIDI](https://4t59m4f784-creator.github.io/AMBER37/manual/midi.html)

Dois osciladores com morphing, filtro ladder, modo Duo e sequências de até 64 passos por timbre. A coleção traz **64 timbres autorais e oito favoritos**. Todas as 128 posições são graváveis.

**Ouça o mesmo timbre nos dois instrumentos.** Cada WAV começa no Sub 37 e termina no Amber 37 com os efeitos em bypass.

[Mophotribe](web/assets/escuta/A08.wav) · [Lead Duo MP](web/assets/escuta/A02.wav) · [Taurjam Bass](web/assets/escuta/A13.wav)

## Beta 1

Testamos a R86 no SMK-37 Pro e a F19 no FM-1 em aparelhos físicos. [Resultados e limites dos testes](docs/BETA.md)

> **SMK-37 Elite · Experimental.** O instalador está disponível, mas ainda não testamos o firmware em uma unidade física do Elite.

O código do firmware e as adaptações do projeto seguem a [GPL-3.0-only](LICENSE). Consulte [Créditos](CREDITS.md), [Licenças dos componentes](LICENSING.md) e [Compilação e execução local](docs/BUILD.md).

## Guias rápidos · Quick guides · Guías rápidas

| Modelo | Português | English | Español |
| --- | --- | --- | --- |
| SMK-37 Pro | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-pt.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-pt.png) | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-en.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-en.png) | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-es.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-es.png) |
| FM-1 | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-pt.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-pt.png) | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-en.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-en.png) | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-es.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-es.png) |

## Librarian

Conecte um instrumento por vez. A [Librarian](web/librarian/index.html) lê as 128 posições salvas por USB MIDI. No SMK-37 Pro ou Elite, use a R86 em modo synth. No FM-1, use a F19. A porta pode aparecer como Felucca. Use Chrome ou Edge em localhost ou HTTPS e permita o acesso MIDI com SysEx. A lista local permite renomear, organizar e ouvir os sons no [simulador](web/simulator/index.html). Exporte uma cópia antes de substituir timbres. Favoritos e ARC são independentes da biblioteca.

## Navegação do FM-1

Na performance, gire **PRESETS** para trocar de timbre, pressione **SEL** para abrir a lista dos bancos ou **HOME** para acessar os oito favoritos. Na lista, use PRESETS ou K1 para percorrer os sons e SELECT ou K4 para trocar de banco. Salve suas edições antes de mudar de som.

## Primeira instalação

**Faça backup antes. Os pacotes FACTORY substituem timbres e configurações.** Use apenas a versão original e o modelo indicados. Se você já tem Amber, SMKSYNTH ou outro firmware alternativo, pare aqui. Esta distribuição não faz atualização preservando dados.

| Instrumento | Origem USB | Identificação final | M-Flasher |
|---|---|---|---|
| SMK-37 Pro | `SMK-37 Pro_016` | `SMK-37 Pro_19844` | [Pro R86](https://4t59m4f784-creator.github.io/AMBER37/downloads/Amber37-Beta1-pro-FACTORY.fwsc) |
| SMK-37 Elite **(experimental)** | `SMK-37 Elite_016` | `SMK-37 Elite_19844` | [Elite R86](https://4t59m4f784-creator.github.io/AMBER37/downloads/Amber37-Beta1-elite-FACTORY.fwsc) |
| FM-1 | `FM-1_015` | `FM-1_19855` | [FM-1 F19](https://4t59m4f784-creator.github.io/AMBER37/downloads/Amber37-Beta1-fm1-FACTORY.fwsc) |

1. Guarde o backup e obtenha previamente o firmware de recuperação do fabricante para o modelo exato. Feche a DAW e os editores MIDI. Desligue a monitoração.
2. Use um único instrumento, alimentação estável e cabo USB de dados. No instalador em Chrome ou Edge, permita MIDI com SysEx. **Identificar** só consulta. Compare o nome com a etiqueta do aparelho. Se divergirem, interrompa o processo.
3. Selecione o modelo físico, confirme o backup e só então autorize a gravação. Aguarde a identificação final. Não troque de aparelho, feche a página ou desligue durante a escrita.
4. Para M-Flasher, baixe o arquivo exato na tabela acima. Confira [SHA-256](web/downloads/SHA256SUMS). A instalação manual não passa pelas verificações do navegador.
5. Se houver falha, preserve a alimentação e o registro. Consulte [recuperação e limites](docs/BETA.md) antes de tentar outra operação.

## Para tocar

Comece em **A01 · WELCOME LADDER**. Os [timbres de fábrica](web/manual/presets.csv) ocupam os bancos A–D. Os bancos E–H começam em INIT.

- Dois osciladores com morphing, suboscilador, ruído rosa, feedback, filtro ladder, drive e dois moduladores. Em Duo, os osciladores podem seguir notas diferentes.
- Sequências de até 64 passos por timbre, arpejador, chorus, delay analógico ou ping-pong e reverb.
- No SMK, pressione **PATCH** na tela de performance para alternar entre favoritos (FAV) e expressão (XP). Experimente A04, segure uma nota e varie a pressão nos pads 9 e 10. O modo controlador MIDI por USB, Bluetooth e Wi-Fi funciona separadamente da síntese.
- No FM-1, use a interface do módulo ou um teclado externo. A pressão de canal chega por MIDI. O modo controlador do SMK é exclusivo dos teclados.

No sintetizador, use CC 19 para cutoff, CC 21 para ressonância e CC 18 para drive. [Especificação em CSV](web/manual/Amber37-MIDI.csv) · [English MIDI chart](web/manual/midi-en.html) · [Mapa MIDI en español](web/manual/midi-es.html).

## Projeto

O Amber nasceu no KONSEQUENT DSP LAB a partir da C10, uma adaptação local do KONSEQUENT 37. Marcus conduziu o desenvolvimento musical e os testes com assistência de ChatGPT e Codex. Mais de 70 protótipos ajudaram a ajustar o instrumento por escuta e medições. O site reúne gravações de Mophotribe, Lead Duo MP e Taurjam Bass e três comparações do comportamento dos osciladores e do filtro.

Projeto independente, sem vínculo, patrocínio ou endosso da Moog ou da M-VAVE. O Sub 37 foi usado como referência sonora. O desenvolvimento da síntese não envolveu engenharia reversa do circuito ou do firmware do Sub 37. As imagens são ilustrações conceituais. O firmware não muda o acabamento do aparelho.

[Estado dos testes e suporte](docs/BETA.md) · [Compilação](docs/BUILD.md) · [Histórico](CHANGELOG.md) · [Licenças](LICENSING.md)
