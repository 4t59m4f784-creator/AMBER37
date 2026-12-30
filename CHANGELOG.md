# Beta 4 · SMK-37 Pro e Elite R99 · FM-1 F30

**USB MIDI Host** · Toque o Amber com um controlador USB ou sincronize uma bateria eletrônica sem computador. Use um periférico USB MIDI 1.0 full speed com alimentação própria. Desconecte o computador antes de ligar o Host. O Amber não alimenta a porta e o Host volta a OFF a cada partida.

- **Página 1** · K3 define o canal MIDI de entrada e saída. OMNI recebe em todos e envia no canal 1. Em K4, NOTES OUT seleciona OFF, KEYS ou KEYS+SEQ. Ao tocar ARP ou SEQ, KEYS+SEQ envia a frase gerada sem duplicar a nota de disparo.
- **Página 2** · A partir de PLAY, pressione GLOBE duas vezes no SMK ou GLO duas vezes no FM-1. K1 liga o Host. K2 filtra clock e transporte. K3 filtra as notas recebidas. K4 HOST OUT restringe o que pode voltar ao periférico. Para tocar sem eco, deixe OFF. Para enviar apenas sincronismo, use CLOCK e habilite o clock USB também na página 1.
- **Sincronismo** · EXT substitui o BPM ao seguir clock externo. O tempo interno volta após mais de meio segundo sem pulsos. O comando Stop sozinho pode manter o clock externo.
- **Oitavas** · Em zero, os dois botões ficam apagados. Na direção escolhida, a luz é fixa na primeira oitava, pisca na segunda e pisca mais rápido na terceira.
- **SMK-37 Pro e Elite R99** · Segure OCT− e OCT+ por um segundo para alternar entre sintetizador e controlador MIDI. Solte os dois antes de repetir. O menu MODE passou para GLOBE 3/3. Desligue o Host antes da troca. A roda de modulação em modo controlador ganhou ajuste de extremos e estabilidade. K2 em GLOBE 1/3 seleciona o tema e K5 na segunda página ajusta o brilho dos pads.
- **FM-1 F30** · Compatibilidade de gravação ampliada para o chip de flash UC25HQ80 (B36014). SELECT muda o tema em GLO 1/2 e controla os LEDs de passo em GLO 2/2.
- **Som** · Mantidos os algoritmos de síntese e efeitos, os 64 timbres e os oito favoritos de fábrica.

Faça backup antes. Para atualizar a Beta 1, 2 ou 3, prefira o instalador web. No M-Flasher use apenas **MFLASHER-UPDATE** do modelo correto. Um UPDATE do instalador web usado no M-Flasher pode apagar os bancos. **FACTORY** apaga os dados e serve somente para primeira instalação com SMK V016 ou FM-1 V015. Desligue o USB Host para usar a Librarian ou o instalador.

[Manual PT](https://4t59m4f784-creator.github.io/AMBER37/manual/?lang=pt#host) · [Manual EN](https://4t59m4f784-creator.github.io/AMBER37/manual/?lang=en#host) · [Manual ES](https://4t59m4f784-creator.github.io/AMBER37/manual/?lang=es#host)

# Beta 3 · SMK-37 Pro e Elite R93 · FM-1 F26

- **SMK-37 Pro e Elite · R93** — Em GLOBAL, K7 escolhe TRS, USB ou BOTH para enviar MIDI Clock pelas duas saídas. K5 em ARP acompanha o arpejador e o sequenciador. ON envia pulsos contínuos. K6 habilita Start e Stop. PLAY salva o tema escolhido em K2. SAVE grava também as opções de clock e o timbre de partida.
- **FM-1 · F26** — Em GLO, K2 em ARP+SEQ mantém o envio de clock por USB. CLK+ST acrescenta Start e Stop. PLAY salva essas preferências e o tema escolhido com SELECT. Em PLAY, os dois temas mostram o nível aproximado da bateria entre MIDI e VOL.
- Para USB MIDI, use um computador ou host compatível. Desative o retorno de clock para o Amber e evite enviar dois fluxos ao mesmo receptor.
- O FM-1 limpa as bordas do osciloscópio ao trocar de tema. Os limiares do indicador de bateria seguem a referência do [fm1-base](https://github.com/charlesvestal/fm1-base/blob/1842e0b8ba8210474712ef7a00f8c50e0c84411a/device/plat_fm1.c#L45-L64), de Charles Vestal e colaboradores.
- O SMK-37 Elite passa a ter o mesmo suporte do Pro após os testes da comunidade.
- **Aviso de atualização.** Faça backup e prefira o instalador web. No M-Flasher, os UPDATE antigos das Betas 2 e 3 podem apagar timbres. Use os [MFLASHER-UPDATE da versão atual](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=pt&v=beta4#mflasher). FACTORY é exclusivo para primeira instalação com SMK V016 ou FM-1 V015 e apaga os dados.
- Síntese, efeitos, 64 timbres e oito favoritos de fábrica permanecem iguais aos da Beta 2.

# Beta 2 · SMK-37 Pro e Elite R92 · FM-1 F25

## Painel

- Classic e Bronze ficam disponíveis no mesmo firmware. No SMK, Classic é o padrão. O fundo da abertura segue o tema salvo em toda a tela, corrigindo as faixas azuis no Bronze. No FM-1, Bronze é o padrão e a placa sobre fundo preto aparece na partida nos dois temas.
- O Bronze combina osciloscópio, controles rotativos e indicadores de efeitos. As páginas de edição do FM-1 mostram os controles ativos. O desenho do envelope representa ataque e release em zero com segmentos verticais.
- No SMK, abra GLOBAL, gire K2 e pressione PLAY para salvar o tema. No FM-1, abra GLO, gire SELECT e pressione PLAY para gravar as preferências.

## Sincronismo

- SMK-37 Pro e Elite enviam MIDI Clock a 24 pulsos por semínima na saída TRS. O relógio acompanha os quadros de áudio para evitar o afastamento progressivo entre pulsos e ataques. Em GLOBAL, K5 seleciona OFF, ARP (arpejador e sequenciador) ou ON (contínuo). K6 habilita Start e Stop. SAVE grava também os ajustes de partida.
- FM-1 envia pulsos MIDI Clock pela USB durante o arpejador e o sequenciador. Em GLO, use K2 em ARP+SEQ. Não há envio de Start ou Stop no módulo.
- A entrada de clock USB tem prioridade. Use uma única fonte de sincronismo.

## Instalação

- O instalador identifica o instrumento e separa primeira instalação de atualização. FACTORY apaga os dados e exige SMK original V016 ou FM-1 original V015. Use a atualização automática pelo navegador. Faça backup e prefira o instalador web. No M-Flasher, os UPDATE antigos das Betas 2 e 3 podem apagar timbres. Use os [MFLASHER-UPDATE da versão atual](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=pt&v=beta4#mflasher). Faça backup e salve edições antes de começar.
- A tela de gravação exibe AMBER 37, MARCUS PADRINI e o andamento. O firmware de origem pode exibir UPDATING antes da entrada do carregador. Aguarde a confirmação no navegador.
- A coleção de 64 timbres e oito favoritos permanece a mesma.

# Beta 1 · R86 e F19

## FM-1 · F19 e ferramentas web

A F19 (FM-1_19855) mantém o suporte USB da F18 à Librarian. Na performance, PRESETS troca de timbre sem sair da tela. SEL abre a lista dos bancos A–H. HOME abre os oito favoritos na performance. A síntese, os efeitos e a coleção de fábrica permanecem iguais aos da F17.

A Librarian lê as posições salvas no instrumento, exporta bancos e permite restaurar timbres. O simulador inclui os 64 timbres de fábrica. Os guias do FM-1 em português, inglês e espanhol acompanham a nova navegação.

O pacote FACTORY destina-se ao FM-1 original V015. Quem já instalou a F19 pode continuar usando o instrumento sem reinstalar.

## FM-1 · F17

O programa de primeira instalação agora identifica o FM-1 como FM-1_19853. A F17 encerra as caudas ao trocar de timbre e inicia o processamento dos efeitos ao receber o primeiro sinal do novo programa. A modulação dos efeitos pode começar em outra fase. O painel e a execução em RAM foram otimizados. O D06 Sky Lead em notas agudas com todos os efeitos permanece próximo do limite de processamento. O SMK continua na R86.

Use o pacote FACTORY exclusivamente no FM-1 com firmware original compatível. Ele pode apagar dados. A instalação de bancada da F17 foi testada como atualização da F16. A instalação de fábrica foi testada em simulação.

## Instrumentos e coleção

- SMK-37 Pro R86 e FM-1 F19 testados em hardware. O SMK-37 Elite R86 tem identificação própria e foi validado pela comunidade em testes posteriores. A instalação permanece disponível por USB e M-Flasher.
- Instalação inicial com 64 sons, 64 espaços para o músico e oito favoritos. Primeiro som A01. Atalho PATCH no SMK para alternar favoritos e pads de expressão.
- Distribuição web em português, inglês e espanhol. Player por timbre e três comparações A/B. Manuais, mapa MIDI, calculadora e pacotes para M-Flasher.
- [Limites conhecidos e ensaios](docs/BETA.md). Sem atualização incremental nesta distribuição.

## Tela de instalação · SMK-37 Pro, Elite e FM-1

O carregador USB da Beta 1 exibe AMBER 37, a barra de progresso e a assinatura MARCUS PADRINI nos três instrumentos. A marca de 100% aparece após a confirmação da transferência e a verificação da gravação. Aguarde o reinício e a identificação final no instalador.

O instalador e os pacotes FACTORY incluem a tela de instalação. Quem já usa R86 no SMK ou F19 no FM-1 dispensa reinstalação. O M-Flasher em Download Mode tem seu próprio fluxo e pode gravar sem mostrar essa tela no instrumento.
