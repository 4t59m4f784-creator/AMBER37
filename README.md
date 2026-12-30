# Amber 37 · Beta 4

> **M-Flasher · [Downloads da Beta 4](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=pt&v=beta4#mflasher).** Para atualizar da Beta 1, 2 ou 3, faça backup e use apenas o arquivo do seu modelo com `MFLASHER-UPDATE` no nome. Os arquivos antigos `-UPDATE.fwsc` sem `MFLASHER` podem apagar os timbres no M-Flasher.
>
> **[English](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=en&v=beta4#mflasher)** · Back up first. For M-Flasher updates from Beta 1, 2 or 3, use only the new `MFLASHER-UPDATE` file for your model. Older UPDATE files may erase presets.
>
> **[Español](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=es&v=beta4#mflasher)** · Haz una copia de seguridad. Para actualizar desde las betas 1, 2 o 3 con M-Flasher, usa solo el nuevo archivo `MFLASHER-UPDATE` de tu modelo. Los UPDATE anteriores pueden borrar presets.

![Amber 37, ilustração conceitual do teclado branco em nogueira](web/assets/estudio.png)

**Sintetizador virtual analógico inspirado no som e na expressividade do Moog Sub 37.** Firmware independente de Marcus Padrini para M-VAVE SMK-37 Pro, SMK-37 Elite e FM-1.

[**Site em português**](https://4t59m4f784-creator.github.io/AMBER37/) · [English](https://4t59m4f784-creator.github.io/AMBER37/en.html) · [Español](https://4t59m4f784-creator.github.io/AMBER37/es.html)

[**Toque o Amber 37**](https://4t59m4f784-creator.github.io/AMBER37/simulator/?lang=pt) · [Librarian](https://4t59m4f784-creator.github.io/AMBER37/librarian/?lang=pt) · [Instalador](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=pt) · [Manual](https://4t59m4f784-creator.github.io/AMBER37/manual/?lang=pt) · [Mapa MIDI](https://4t59m4f784-creator.github.io/AMBER37/manual/midi.html)

Dois osciladores com morphing, filtro ladder, modo Duo e sequências de até 64 passos por timbre. A coleção traz **64 timbres autorais e oito favoritos**. Todas as 128 posições são graváveis.

**Ouça o mesmo timbre nos dois instrumentos.** Cada WAV começa no Sub 37 e termina no Amber 37 com os efeitos em bypass.

[Mophotribe](web/assets/escuta/A08.wav) · [Lead Duo MP](web/assets/escuta/A02.wav) · [Taurjam Bass](web/assets/escuta/A13.wav)

## Beta 4 · USB MIDI Host

**USB MIDI Host** · Toque o Amber com um controlador USB ou sincronize uma bateria eletrônica sem computador. Use um periférico USB MIDI 1.0 full speed com alimentação própria. Desconecte o computador antes de ligar o Host. O Amber não alimenta a porta e o Host volta a OFF a cada partida.

- **Página 1** · K3 define o canal MIDI de entrada e saída. OMNI recebe em todos e envia no canal 1. Em K4, NOTES OUT seleciona OFF, KEYS ou KEYS+SEQ. Ao tocar ARP ou SEQ, KEYS+SEQ envia a frase gerada sem duplicar a nota de disparo.
- **Página 2** · A partir de PLAY, pressione GLOBE duas vezes no SMK ou GLO duas vezes no FM-1. K1 liga o Host. K2 filtra clock e transporte. K3 filtra as notas recebidas. K4 HOST OUT restringe o que pode voltar ao periférico. Para tocar sem eco, deixe OFF. Para enviar apenas sincronismo, use CLOCK e habilite o clock USB também na página 1.
- **Sincronismo** · EXT substitui o BPM ao seguir clock externo. O tempo interno volta após mais de meio segundo sem pulsos. O comando Stop sozinho pode manter o clock externo.
- **Oitavas** · Em zero, os dois botões ficam apagados. Na direção escolhida, a luz é fixa na primeira oitava, pisca na segunda e pisca mais rápido na terceira.
- **SMK-37 Pro e Elite R99** · Segure OCT− e OCT+ por um segundo para alternar entre sintetizador e controlador MIDI. Solte os dois antes de repetir. O menu MODE passou para GLOBE 3/3. Desligue o Host antes da troca. A roda de modulação em modo controlador ganhou ajuste de extremos e estabilidade. K2 em GLOBE 1/3 seleciona o tema e K5 na segunda página ajusta o brilho dos pads.
- **FM-1 F30** · Compatibilidade de gravação ampliada para o chip de flash UC25HQ80 (B36014). SELECT muda o tema em GLO 1/2 e controla os LEDs de passo em GLO 2/2.
- **Som** · Mantidos os algoritmos de síntese e efeitos, os 64 timbres e os oito favoritos de fábrica.

[Manual PT](https://4t59m4f784-creator.github.io/AMBER37/manual/?lang=pt#host) · [Manual EN](https://4t59m4f784-creator.github.io/AMBER37/manual/?lang=en#host) · [Manual ES](https://4t59m4f784-creator.github.io/AMBER37/manual/?lang=es#host)

![SMK-37 Global, USB Host e seletor de modo nos temas Classic e Bronze](web/assets/global-smk.png)

## Classic e Bronze

**Classic e Bronze** convivem no mesmo firmware. O SMK inicia em Classic, com a abertura do tema salvo. No FM-1, Bronze é o padrão e a placa de bronze aparece ao ligar nos dois temas.

| SMK-37 · Classic | SMK-37 · Bronze | FM-1 · Bronze | FM-1 · Bronze |
| --- | --- | --- | --- |
| ![Performance Classic](web/assets/theme-classic.png) | ![Performance Bronze](web/assets/theme-bronze.png) | ![Filtro](web/assets/theme-fm1.png) | ![Envelope](web/assets/theme-envelope.png) |

- **SMK-37 Pro e Elite · R99** — Em GLOBAL, K7 escolhe TRS, USB ou BOTH para enviar MIDI Clock pelas duas saídas. K5 em ARP acompanha o arpejador e o sequenciador. ON envia pulsos contínuos. K6 habilita Start e Stop. PLAY salva o tema escolhido em K2. BT grava também as opções de clock e o timbre de partida.
- **FM-1 · F30** — Em GLO, K2 em ARP+SEQ mantém o envio de clock por USB. CLK+ST acrescenta Start e Stop. PLAY salva essas preferências e o tema escolhido com SELECT. Em PLAY, os dois temas mostram o nível aproximado da bateria entre MIDI e VOL.
- Para usar áudio e MIDI com o computador, desligue o USB Host. Desative o retorno de clock para o Amber e evite enviar dois fluxos ao mesmo receptor.

[Novidades](CHANGELOG.md) · [Resultados e limites dos testes](docs/BETA.md)

Agradecemos aos beta testers que validaram o Amber 37 no SMK-37 Elite.

O código do firmware e as adaptações do projeto seguem a [GPL-3.0-only](LICENSE). Consulte [Créditos](CREDITS.md), [Licenças dos componentes](LICENSING.md) e [Compilação e execução local](docs/BUILD.md).

## Guias rápidos · Quick guides · Guías rápidas

| Modelo | Português | English | Español |
| --- | --- | --- | --- |
| SMK-37 Pro / Elite | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-pt.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-pt.png) | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-en.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-en.png) | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-es.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-smk37-es.png) |
| FM-1 | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-pt.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-pt.png) | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-en.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-en.png) | [PDF A3](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-es.pdf) · [PNG](https://4t59m4f784-creator.github.io/AMBER37/guides/amber37-fm1-es.png) |

## Librarian

Desative USB Host e conecte um instrumento por vez. A [Librarian](web/librarian/index.html) lê as 128 posições salvas por USB MIDI. No SMK-37 Pro ou Elite, use o modo synth. Há suporte às Betas 1, 2 e 3. A porta pode aparecer como Felucca. Use Chrome ou Edge em localhost ou HTTPS e permita o acesso MIDI com SysEx. A lista local permite renomear, organizar e ouvir os sons no [simulador](web/simulator/index.html). Exporte uma cópia antes de substituir timbres. Favoritos e ARC são independentes da biblioteca.

## Navegação do FM-1

Na performance, gire **PRESETS** para trocar de timbre, pressione **SEL** para abrir a lista dos bancos ou **HOME** para acessar os oito favoritos. Na lista, use PRESETS ou K1 para percorrer os sons e SELECT ou K4 para trocar de banco. Salve suas edições antes de mudar de som.

## Instalar ou atualizar

**Faça backup antes. Os pacotes FACTORY substituem timbres e configurações.** Use apenas a versão original e o modelo indicados. Já usa o Amber 37 Beta 1, 2 ou 3? Salve suas edições e use o [instalador web](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=pt). Ele seleciona automaticamente o pacote UPDATE para manter os dados salvos. Outros firmwares alternativos exigem a restauração prévia do original compatível.

### M-Flasher · Atualizar da Beta 1, 2 ou 3 para a Beta 4

[SMK-37 Pro ↓](https://4t59m4f784-creator.github.io/AMBER37/downloads/mflasher/Amber37-Beta4-pro-MFLASHER-UPDATE.fwsc) · [SMK-37 Elite ↓](https://4t59m4f784-creator.github.io/AMBER37/downloads/mflasher/Amber37-Beta4-elite-MFLASHER-UPDATE.fwsc) · [FM-1 ↓](https://4t59m4f784-creator.github.io/AMBER37/downloads/mflasher/Amber37-Beta4-fm1-MFLASHER-UPDATE.fwsc) · [SHA-256](web/downloads/mflasher/SHA256SUMS)

O M-Flasher pode indicar uma mudança no mapa de memória porque o arquivo termina antes dos bancos. Se tiver dúvida, cancele e use o instalador web. Os novos pacotes foram validados em simulação com o código do M-Flasher, sem gravação física. Se você já perdeu timbres, preserve o backup anterior em **Backups**. Reinstalar não recupera dados apagados.

### M-Flasher · Primeira instalação com firmware original

| Instrumento | Origem USB | Identificação final | M-Flasher |
|---|---|---|---|
| SMK-37 Pro | `SMK-37 Pro_016` | `SMK-37 Pro_19877` | [Pro R99](https://4t59m4f784-creator.github.io/AMBER37/downloads/Amber37-Beta4-pro-FACTORY.fwsc) |
| SMK-37 Elite | `SMK-37 Elite_016` | `SMK-37 Elite_19877` | [Elite R99](https://4t59m4f784-creator.github.io/AMBER37/downloads/Amber37-Beta4-elite-FACTORY.fwsc) |
| FM-1 | `FM-1_015` | `FM-1_19878` | [FM-1 F30](https://4t59m4f784-creator.github.io/AMBER37/downloads/Amber37-Beta4-fm1-FACTORY.fwsc) |

**FM-1** · Se o FM-1 já mostra FLASH UNAVAILABLE, a versão anterior pode bloquear a atualização USB. Não use FACTORY para tentar corrigir o erro. Anote a versão e a mensagem e procure suporte.

### Cuidados durante a instalação

1. Guarde o backup e obtenha previamente o firmware de recuperação do fabricante para o modelo exato. Feche a DAW e os editores MIDI. Desligue a monitoração.
2. Use um único instrumento, alimentação estável e cabo USB de dados. No instalador em Chrome ou Edge, permita MIDI com SysEx. **Identificar** só consulta. Compare o nome com a etiqueta do aparelho. Se divergirem, interrompa o processo.
3. Selecione o modelo físico, confirme o backup e só então autorize a gravação. Aguarde a identificação final. Não troque de aparelho, feche a página ou desligue durante a escrita.
4. Use FACTORY apenas para a primeira instalação com firmware original. Confira [SHA-256 de FACTORY e do instalador web](web/downloads/SHA256SUMS). A instalação manual não passa pelas verificações do navegador.
5. Se houver falha, preserve a alimentação e o registro. Consulte [recuperação e limites](docs/BETA.md) antes de tentar outra operação.

## Para tocar

Comece em **A01 · WELCOME LADDER**. Os [timbres de fábrica](web/manual/presets.csv) ocupam os bancos A–D. Os bancos E–H começam em INIT.

- Dois osciladores com morphing, suboscilador, ruído rosa, feedback, filtro ladder, drive e dois moduladores. Em Duo, os osciladores podem seguir notas diferentes.
- Sequências de até 64 passos por timbre, arpejador, chorus, delay analógico ou ping-pong e reverb.
- No SMK, pressione **PATCH** na tela de performance para alternar entre favoritos (FAV) e expressão (XP). Experimente A04, segure uma nota e varie a pressão nos pads 9 e 10. O modo controlador MIDI por USB, Bluetooth e Wi-Fi funciona separadamente da síntese.
- No FM-1, use a interface do módulo ou um teclado externo. A pressão de canal chega por MIDI. O modo controlador do SMK é exclusivo dos teclados.

No sintetizador, use CC 19 para cutoff, CC 21 para ressonância e CC 18 para drive. [Especificação em CSV](web/manual/Amber37-MIDI.csv) · [English MIDI chart](web/manual/midi-en.html) · [Mapa MIDI en español](web/manual/midi-es.html).

## Projeto

O Amber nasceu no KONSEQUENT DSP LAB a partir da C10, uma adaptação local do [KONSEQUENT 37 de swtdr34mz](https://github.com/swtdr34mz-afk/Konsequent-37). Marcus conduziu o desenvolvimento musical e os testes com assistência de ChatGPT e Codex. Mais de 70 protótipos ajudaram a ajustar o instrumento por escuta e medições. O site reúne gravações de Mophotribe, Lead Duo MP e Taurjam Bass e três comparações do comportamento dos osciladores e do filtro.

Projeto independente, sem vínculo, patrocínio ou endosso da Moog ou da M-VAVE. O Sub 37 foi usado como referência sonora. O desenvolvimento da síntese não envolveu engenharia reversa do circuito ou do firmware do Sub 37. As imagens são ilustrações conceituais. O firmware não muda o acabamento do aparelho.

[Estado dos testes e suporte](docs/BETA.md) · [Compilação](docs/BUILD.md) · [Histórico](CHANGELOG.md) · [Licenças](LICENSING.md)
