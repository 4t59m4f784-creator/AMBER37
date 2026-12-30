# Beta 4 · Validação e recuperação

Faça backup antes. Para atualizar a Beta 1, 2 ou 3, prefira o instalador web. No M-Flasher use apenas **MFLASHER-UPDATE** do modelo correto. Um UPDATE do instalador web usado no M-Flasher pode apagar os bancos. **FACTORY** apaga os dados e serve somente para primeira instalação com SMK V016 ou FM-1 V015. Desligue o USB Host para usar a Librarian ou o instalador.

- SMK-37 Pro R99 e FM-1 F30 passaram pela bancada física via USB. Nos dois aparelhos, a conferência depois da atualização encontrou as mesmas 128 posições e os mesmos oito favoritos do backup. O teste de recepção acompanhou 120, 160 e 80 BPM e o retorno ao tempo local. A R99 Elite teve validação por software nesta rodada.
- Os executáveis aprovados ocupam 244.604 de 245.760 bytes em cada SMK e 200.172 de 466.944 bytes no FM-1. A versão de primeira instalação e a atualização usam a mesma aplicação por modelo.
- Os ensaios de software cobriram primeira instalação e atualização das Betas 1, 2 e 3, escrita interrompida, integridade dos bancos e favoritos nos SMK e regiões protegidas no FM-1. A nova identificação de flash do FM-1 foi verificada em software. A compatibilidade com periféricos USB depende da classe, da velocidade e da alimentação.
- Se a gravação for interrompida, preserve a alimentação, o log e o perfil do navegador. Retome pelo mesmo instalador com o mesmo instrumento. Não use FACTORY para tentar recuperar timbres. Em caso de erro de flash, anote a mensagem e a identificação do dispositivo antes de tentar de novo.

**FM-1** · Se o FM-1 já mostra FLASH UNAVAILABLE, a versão anterior pode bloquear a atualização USB. Não use FACTORY para tentar corrigir o erro. Anote a versão e a mensagem e procure suporte.

## Histórico da Beta 3

A comunidade testou o Amber 37 no SMK-37 Elite e confirmou o funcionamento do modelo. Os resultados quantitativos abaixo são simulações da R93 e da F26. A precisão da leitura de bateria, o tempo de resposta em USB e o consumo de CPU destas compilações ainda precisam de medição física.

- Na simulação do SMK em BOTH a 120 BPM, cada saída enviou 28.800 pulsos em dez minutos. A simulação do FM-1 em CLK+ST verificou uma mensagem de início e uma de parada por execução do arpejador e do sequenciador.
- A comparação dos 64 timbres em computador produziu áudio idêntico ao da Beta 2. Os objetos compilados da síntese e dos efeitos coincidem com os da versão anterior.
- A aplicação ocupa 244.816 de 245.760 bytes no Pro, 244.824 de 245.760 no Elite e 193.792 de 466.944 no FM-1. A margem de flash não mede a folga de processamento.
- O instalador separa a primeira instalação da atualização e verifica modelo, origem e integridade. Faça backup. Instalações FACTORY substituem os dados. Faça backup e prefira o instalador web. No M-Flasher, os UPDATE antigos das Betas 2 e 3 podem apagar timbres. Use somente os [novos MFLASHER-UPDATE da Beta 3](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=pt&v=beta3-mf1#mflasher). Se já perdeu timbres, preserve o backup anterior à atualização em Backups no M-Flasher. Evite novas gravações.

Se a conexão cair durante a gravação, mantenha o aparelho alimentado e reabra o site no mesmo computador, navegador e perfil. Identifique o instrumento novamente. A retomada exige o registro local do pacote correspondente. Mantenha os dados do site e não troque de aparelho. Se o instrumento já indicar Beta 3, não reinstale. Se a retomada falhar, guarde o log e abra um chamado.

## Histórico da Beta 2


A saída TRS foi validada pelo músico no SMK-37 Pro. Na bancada de desenvolvimento, o Pro completou 22.057 blocos nos dois temas e o FM-1 completou 20.591 blocos na rodada de performance com USB CLOCK. Não houve atraso de renderização nem FX BYPASS nessas rodadas. Estes dados são da validação dos recursos em desenvolvimento. A verificação dos pacotes finais é feita em computador.

## Histórico da Beta 1

### Verificações da versão anterior

As aplicações R86 do SMK-37 Pro e F19 do FM-1 foram testadas em aparelhos físicos. Os três pacotes de primeira instalação FACTORY foram verificados em simulação.

| Alvo | Evidência | Ainda precisa de teste |
|---|---|---|
| SMK-37 Pro | A aplicação R86 passou pela coleção no SMK vermelho. As gravações e os gráficos da página são dessa aplicação. | Instalação pelo novo site desde V016, partida a frio, gravação e releitura nos dois tipos de flash. |
| SMK-37 Elite | Compilação com identificação própria. O objeto de síntese coincide com o da R86 Pro de referência. | Identidade USB de fábrica, primeira instalação, pads, teclado, áudio, rádio e persistência em um Elite físico. |
| FM-1 | F19 (19855) testada no módulo por USB, incluindo leitura e restauração de timbres pela Librarian. O pacote FACTORY usa a mesma aplicação e foi verificado em simulação. | Primeira instalação física desde V015 com o pacote FACTORY da F19. |

## Resultados de bancada

Na sessão R86 no Pro vermelho com master em 80%, 50 dos 64 timbres ficaram em ARC e 14 usaram AA SAFE. O maior PEAK registrado na coleção foi 4840,625 µs em A05. No teste separado, o sequenciador B13 a 190 BPM chegou a 4722,5 µs e o arpejador a 170 BPM com varredura a 4459,417 µs. Os números valem para este aparelho e estes ensaios. A margem de alguns timbres é pequena. AA SAFE é uma proteção automática. FX BYPASS, falhas de áudio e reinícios devem ser reportados.

Na F19 do FM-1, percorremos as 64 posições de A01 a D16 no módulo de teste, com captura USB. Parte da memória tinha edições locais. Em 35.874 blocos, 59 posições ficaram em ARC e cinco usaram AA SAFE. O pico foi de 4.577,792 µs em C08. Em ensaios separados, B13 em sequência a 190 BPM por 60 segundos chegou a 4.453,375 µs, o arpejo de teste a 170 BPM a 4.341,417 µs e A05 com arpejo a 120 BPM a 4.535,333 µs. Nos saltos de oitava de D06, medimos 4.859,833 µs, com 74,375 µs de margem para a proteção preventiva. Não registramos atrasos, blocos inválidos ou FX BYPASS nessa rodada.

### Histórico da F17

No FM-1 F17, 59 timbres ficaram em ARC e cinco em AA SAFE. O maior pico da coleção foi de 4.577,583 µs no C08. O sequenciador B13 a 190 BPM chegou a 4.460,875 µs. No arpejador a 170 BPM com os três efeitos, o pico foi de 4.293,417 µs. Em um teste separado de ataques agudos repetidos, D06 Sky Lead chegou a 4.919,917 µs, apenas 14,291 µs abaixo da proteção preventiva. Não houve FX BYPASS na rodada. A fase inicial dos efeitos pode variar desde que a F17 passou a aguardar o primeiro sinal do novo timbre.

### Verificação dos pacotes

Os 128 registros de 452 bytes do SMK foram comparados com os valores internos do FM-1 e os CRCs do mapa. Os oito índices de favoritos conferem.

Nas simulações em computador, cada imagem SMK foi confrontada com os dados de fábrica. Foram ensaiadas 82 interrupções de apagamento e 1249 pontos de escrita por modelo. O ensaio do FM-1 cobriu pacote danificado, nova tentativa, conclusão interrompida, chip desconhecido e áreas protegidas. Os testes web substituem a porta MIDI por uma simulação. Eles conferem identidade, integridade do pacote, seleção cruzada, retomada e fluxo até o retorno do produto esperado. Esses testes não medem integridade elétrica nem latência USB de aparelhos reais.

## Se a instalação parar

- Mantenha o cabo e a alimentação estáveis. Aguarde o fim da operação. Guarde uma cópia do log, do nome USB e da versão. Evite tentativas com outros arquivos.
- Se o instrumento estiver no carregador de atualização, reabra a mesma página, no mesmo navegador, endereço e perfil, com o mesmo instrumento. Identifique de novo. A opção de retomar exige a sessão correspondente ao arquivo e ao modelo. O identificador de modelo não diferencia duas unidades iguais. Não substitua o aparelho.
- Se já voltou com a identificação final, confira a inicialização antes de repetir qualquer operação. Se aparecer uma identificação desconhecida, houver divergência entre etiqueta e USB ou faltar a sessão, interrompa e relate o caso.
- Voltar ao firmware original requer o pacote do fabricante e o procedimento correspondente ao estado real do aparelho. O instalador Beta 1 não executa esse retorno nem recupera timbres apagados. Preserve seu backup em separado.

## Roteiro para testes em hardware

1. Em uma unidade de cada variante, anotar o modelo físico e a identidade original. Conferir o backup e o caminho de volta ao firmware de origem.
2. Instalar com a monitoração fechada. No instalador web, verificar no visor AMBER 37, MARCUS PADRINI e a barra de progresso. Aguardar o reinício. Confirmar o identificador final, A01 em memória limpa, 64 nomes em A–D, INIT em E–H e oito favoritos. Com permissão do proprietário, salvar um teste em uma posição livre, reiniciar e reler.
3. Tocar o início e o fim dos bancos, recarregar favoritos e testar a alternância entre FAV e XP com PATCH e a roda de modulação no SMK. No FM-1, conferir a navegação e o aftertouch externo.
4. Gravar áudio via USB enquanto chegam notas, CC 19, CC 21 e relógio. Testar ARP a 170 BPM e SEQ a 190 BPM, com dois osciladores e efeitos. Guardar BLOCK, PEAK, DEADLINE e INVALID. Testar também sem USB de dados.
5. No SMK, conferir a alternância para controlador, os mapas, MIDI por USB, Bluetooth e Wi-Fi e o retorno à síntese. Registrar falhas com o modelo do [relato de teste](../.github/ISSUE_TEMPLATE/beta.md).
6. Revisar permissões de mídia, licenças, identificações, hashes e as limitações conhecidas antes de decidir sobre a publicação.

## Atualização manual da Beta 1, 2 ou 3

O M-Flasher pode indicar uma mudança no mapa de memória porque o arquivo termina antes dos bancos. Se tiver dúvida, cancele e use o instalador web. Os novos pacotes foram validados em simulação com o código do M-Flasher, sem gravação física. Se você já perdeu timbres, preserve o backup anterior em **Backups**. Reinstalar não recupera dados apagados.

### Verificação do pacote

- Os UPDATE originais são consumidos pelo instalador web. O carregador do Amber ignora o preenchimento após o programa. O M-Flasher copia a imagem diretamente, inclusive esse preenchimento. Use somente os pacotes específicos da pasta [mflasher](../web/downloads/mflasher/).
- A imagem manual termina em 0x41000 no SMK e 0x78000 no FM-1 (limites exclusivos). O descritor PRCT acompanha o tamanho. A área de boot é preservada pelo M-Flasher. Aplicativo, DSP e dados de configuração do aplicativo são idênticos aos do instalador web.
- Para reproduzir, execute `python3 -B tools/mflasher.py` na raiz e confira os hashes em `web/downloads/mflasher/SHA256SUMS`. O script exige as entradas exatas da Beta 4.
- Na Beta 3, testamos as rotinas de planejamento [0.12.1](https://github.com/jvitkauskas/m-flasher/blob/v0.12.1/src/ops.rs#L360-L404) e [0.13.0](https://github.com/jvitkauskas/m-flasher/blob/v0.13.0/src/ops.rs#L406-L528) em Rust e JavaScript. As simulações combinaram imagens das Betas 1 e 2 com setores de teste nos três modelos, além de cópias reais da Beta 3 no Pro e no FM-1. Todos os planos mantiveram intactas as áreas externas à janela do programa. O Elite foi simulado. Os testes não validam a gravação, a reinicialização nem falhas de energia em hardware.
