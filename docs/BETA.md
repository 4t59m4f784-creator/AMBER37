# Beta 1 · o que foi verificado

Esta é uma candidata para bancada. Não houve gravação física dos três pacotes FACTORY como parte deste empacotamento.

| Alvo | Evidência | Ainda precisa de teste |
|---|---|---|
| SMK-37 Pro | A aplicação R86 passou pela coleção no SMK vermelho. As gravações e os gráficos da página são dessa aplicação. | Instalação pelo novo site desde V016, partida a frio, gravação e releitura nos dois tipos de flash. |
| SMK-37 Elite | Compilação com identificação própria. O objeto de síntese coincide com o da R86 Pro de referência. | Identidade USB de fábrica, primeira instalação, pads, teclado, áudio, rádio e persistência em um Elite físico. |
| FM-1 | F9 com coleção embutida na aplicação, verificação do pacote e ensaio do carregador em memória simulada. | Instalação desde V015, ARC, banco, favoritos, teclado externo, áudio e relógio USB com F9 no módulo. |

## Resultados de bancada

Na sessão R86 no Pro vermelho com master em 80%, 50 dos 64 timbres ficaram em ARC e 14 usaram AA SAFE. O maior PEAK registrado na coleção foi 4840,625 µs em A05. No teste separado, o sequenciador B13 a 190 BPM chegou a 4722,5 µs e o arpejador a 170 BPM com varredura a 4459,417 µs. Os números valem para este aparelho e estes ensaios. A margem de alguns timbres é pequena. AA SAFE é uma proteção automática. FX BYPASS, falhas de áudio e reinícios devem ser reportados.

Os 128 registros de 452 bytes do SMK foram comparados com os valores internos do FM-1 e os CRCs do mapa. Os oito índices de favoritos conferem.

Nas simulações em computador, cada imagem SMK foi confrontada com os dados de fábrica. Foram ensaiadas 82 interrupções de apagamento e 1249 pontos de escrita por modelo. O ensaio do FM-1 cobriu pacote danificado, nova tentativa, conclusão interrompida, chip desconhecido e áreas protegidas. Os testes web substituem a porta MIDI por uma simulação. Eles conferem identidade, integridade do pacote, seleção cruzada, retomada e fluxo até o retorno do produto esperado. Esses testes não medem integridade elétrica nem latência USB de aparelhos reais.

## Se a instalação parar

- Mantenha o cabo e a alimentação estáveis. Aguarde o fim da operação. Guarde uma cópia do log, do nome USB e da versão. Evite tentativas com outros arquivos.
- Se o instrumento estiver no carregador de atualização, reabra a mesma página, no mesmo navegador, endereço e perfil, com o mesmo instrumento. Identifique de novo. A opção de retomar exige a sessão correspondente ao arquivo e ao modelo. O identificador de modelo não diferencia duas unidades iguais. Não substitua o aparelho.
- Se já voltou com a identificação final, confira a inicialização antes de repetir qualquer operação. Se aparecer uma identificação desconhecida, houver divergência entre etiqueta e USB ou faltar a sessão, interrompa e relate o caso.
- Voltar ao firmware original requer o pacote do fabricante e o procedimento correspondente ao estado real do aparelho. O instalador Beta 1 não executa esse retorno nem recupera timbres apagados. Preserve seu backup em separado.

## Roteiro antes da distribuição

1. Em uma unidade de cada variante, anotar o modelo físico e a identidade original. Conferir o backup e o caminho de volta ao firmware de origem.
2. Instalar com a monitoração fechada. No instalador web, verificar no visor AMBER 37, MARCUS PADRINI e a barra de progresso. Aguardar o reinício. Confirmar o identificador final, A01 em memória limpa, 64 nomes em A–D, INIT em E–H e oito favoritos. Com permissão do proprietário, salvar um teste em uma posição livre, reiniciar e reler.
3. Tocar o início e o fim dos bancos, recarregar favoritos e testar HOME, XP e a roda no SMK. No FM-1, conferir a navegação e o aftertouch externo.
4. Gravar áudio via USB enquanto chegam notas, CC 19, CC 21 e relógio. Testar ARP a 170 BPM e SEQ a 190 BPM, com dois osciladores e efeitos. Guardar BLOCK, PEAK, DEADLINE e INVALID. Testar também sem USB de dados.
5. No SMK, conferir a alternância para controlador, os mapas, MIDI por USB, Bluetooth e Wi-Fi e o retorno à síntese. Registrar falhas com o modelo do [relato de teste](../.github/ISSUE_TEMPLATE/beta.md).
6. Revisar permissões de mídia, licenças, identificações, hashes e as limitações conhecidas antes de decidir sobre a publicação.
