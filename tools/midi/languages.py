# SPDX-License-Identifier: GPL-3.0-only
"""Translate the chart and its row labels while preserving MIDI values."""
import re
phrases="""Mapa MIDI|MIDI chart|Mapa MIDI
Ressonância|Resonance|Resonancia
Como programar CC, bancos e NRPN|Programming CC, banks and NRPN|Cómo programar CC, bancos y NRPN
Calculadora de NRPN|NRPN calculator|Calculadora de NRPN
Sincronismo e compatibilidade|Sync and compatibility|Sincronización y compatibilidad
Buscar por nome ou número|Search by name or number|Buscar por nombre o número
Todas as seções|All sections|Todas las secciones
Todas as mensagens|All messages|Todos los mensajes
Seção|Section|Sección
Busca|Search|Buscar
Tipo|Type|Tipo
Limpar|Clear|Limpiar
Parâmetro|Parameter|Parámetro
Mensagem|Message|Mensaje
Fino ou|Fine or|Fino o
Valores e uso|Values and usage|Valores y uso
Valor <input|Value <input|Valor <input
Amber 37 é um projeto independente, sem vínculo com a Moog. Atribuições baseadas na|Amber 37 is an independent project, unaffiliated with Moog. Assignments draw on the|Amber 37 es un proyecto independiente, sin relación con Moog. Asignaciones basadas en la
tabela MIDI pública do Sub 37|public Sub 37 MIDI chart|tabla MIDI pública del Sub 37
Esta página apenas consulta dados locais.|This page only reads local data.|Esta página solo consulta datos locales.
 itens| items| elementos
Endereço fora do mapa.|Address not listed.|Dirección fuera del mapa.
Confira o endereço e os valores aceitos pelo parâmetro.|Check the address and supported values.|Revisa la dirección y los valores admitidos.
Protocolo|Protocol|Protocolo
Expressão|Expression|Expresión
EG filtro|Filter EG|EG filtro
Filtro|Filter|Filtro
Voz|Voice|Voz
0–24 semitons|0–24 semitones|0–24 semitonos
 alta| high| alta
reservado|reserved|reservado
uníssono|unison|unísono
divisão|division|división
Banco |Bank |Banco 
Seleção NRPN|NRPN select|Selección NRPN
Cancela NRPN|Cancel NRPN|Cancela NRPN
Tempo interno|Internal tempo|Tempo interno
velocidade 0 solta|velocity 0 releases|velocidad 0 suelta
centro 8192|center 8192|centro 8192
Aftertouch de canal|Channel pressure|Presión de canal
posições disponíveis|available slots|posiciones disponibles
24 pulsos por semínima|24 pulses per quarter note|24 pulsos por negra
Transporte externo|External transport|Transporte externo
A mudança solta as notas.|Changing this releases notes.|El cambio suelta las notas.
Ambos acionam a rotina de pânico.|Both trigger panic.|Ambos activan la rutina de pánico.
Bypass manual. A proteção do DSP continua ativa.|Manual bypass. DSP protection stays active.|Bypass manual. La protección del DSP sigue activa.
Centro em 64 ou 8192 com o par fino.|Center at 64, or 8192 with the fine pair.|Centro en 64 o 8192 con el par fino.
Centro em 8192.|Center at 8192.|Centro en 8192.
Limite da engine de 10% a 90%.|Engine limits 10% to 90%.|Límite del motor del 10% al 90%.
Delay analógico.|Analog delay.|Delay analógico.
Em SYNC, usa a tabela de divisões.|In SYNC, uses the division table.|En SYNC utiliza la tabla de divisiones.
Liga ARP ou SEQ conforme o padrão.|Enables ARP or SEQ according to the pattern.|Activa ARP o SEQ según el patrón.
Modo livre. 20–740 ms em PP e 20–1200 ms em analógico. Curva quadrática.|Free mode. 20–740 ms ping-pong and 20–1200 ms analog. Quadratic curve.|Modo libre. 20–740 ms en PP y 20–1200 ms en analógico. Curva cuadrática.
REC apenas pelo painel. SEQ usa os passos carregados.|REC from panel only. SEQ uses the loaded steps.|REC solo desde el panel. SEQ usa los pasos cargados.
Roda virtual em tempo real.|Real-time virtual wheel.|Rueda virtual en tiempo real.
Valor disponível mais próximo entre 0, 1, 2, 3, 4, 5, 7, 12 e 24. Acima de 24 fica em 24.|Nearest value among 0, 1, 2, 3, 4, 5, 7, 12 and 24. Maximum 24.|Valor más cercano entre 0, 1, 2, 3, 4, 5, 7, 12 y 24. Máximo 24.
Ver tabela de sincronismo.|See sync table.|Ver tabla de sincronización.
Atua no mesmo knob de RATE. Ative SYNC para ouvir a divisão.|Shares the RATE knob. Enable SYNC to hear the division.|Comparte el control RATE. Activa SYNC para oír la división.
Volume da voz no timbre. Master físico independente.|Voice level in preset. Independent master control.|Nivel de la voz en el preset. Master físico independiente."""
body="""Synth input · OMNI or channel 1–16. Changes affect the current edit. Use SAVE on the instrument to keep them. Use the buttons to filter the chart.|Entrada del sintetizador · OMNI o canal 1–16. Los cambios afectan la edición actual. Usa SAVE en el instrumento para guardarlos. Los botones filtran la tabla.
Use CC alone from 0 to 127. For fine control, send the main CC followed by the fine CC on the same channel within 80 ms. Selector values mark the start of each range. CC 109 uses 0, 32, 64 and 96 for 6, 12, 18 and 24 dB/octave.|Usa CC de 0 a 127. Para control fino envía el CC principal seguido del fino en el mismo canal en 80 ms. Los valores del selector marcan el inicio de cada rango. CC 109 usa 0, 32, 64 y 96 para 6, 12, 18 y 24 dB/octava.
Send CC 0 and CC 32 at zero, then Program Change 0–127. Each bank has 16 slots. A01 = 0, B01 = 16, C01 = 32 and H16 = 127. Some DAWs show 1–128. Factory slots E01–H16 start at INIT.|Envía CC 0 y CC 32 a cero y luego Program Change 0–127. Cada banco tiene 16 posiciones. A01 = 0, B01 = 16, C01 = 32 y H16 = 127. Algunas DAW muestran 1–128. E01–H16 empiezan en INIT.
For NRPN send CC 99, 98, 6 and 38 in order on one channel. Send the value bytes within 80 ms of each other even when the first is zero. Repeat only 6 and 38 for the same target. To deselect, send 99 and 98 with 127 or select an RPN. Keep other CCs out of the pair.|Para NRPN envía CC 99, 98, 6 y 38 en orden por el mismo canal. Envía los bytes de valor en 80 ms incluso si el primero es cero. Repite solo 6 y 38 para el mismo destino. Cancela con 99 y 98 a 127 o seleccionando un RPN. Evita otros CC entre los dos bytes.
Use 12000–12111 for panel order. Effects and tempo start at 12200. Selectors and switches use integer indices. CC 7 controls voice volume independently of master. CC 120 and 123 trigger panic and may stop ARP or SEQ.|Usa 12000–12111 para el orden del panel. Efectos y tempo empiezan en 12200. Selectores e interruptores usan índices enteros. CC 7 controla el volumen de voz independientemente del master. CC 120 y 123 activan pánico y pueden detener ARP o SEQ.
In Beta 1 CC 10 is unused. CC 14 sets OSC 2 wave, CC 16 sets MOD 2 → filter, CC 22 sets tracking. CC 110–112 also use this mapping in DIAGNOSTICS.|En Beta 1 CC 10 queda libre. CC 14 ajusta la onda del OSC 2, CC 16 controla MOD 2 → filtro y CC 22 el seguimiento. CC 110–112 usan esta tabla también en DIAGNOSTICS.
With LFO SYNC, CC 3 and 8 select a division. NRPN 413, 427, 452 and 518 use indices 0–20 in this order — {div}. A dot means dotted and T means triplet. For 1/16 use index 16 or CC 98–103. For 1/8 use 13 or CC 80–85.|Con LFO SYNC, CC 3 y 8 eligen una división. NRPN 413, 427, 452 y 518 usan índices 0–20 en este orden — {div}. El punto indica puntillo y T tresillo. Para 1/16 usa índice 16 o CC 98–103. Para 1/8 usa 13 o CC 80–85.
Published assignments are used where possible. LFO ranges, divisions, bend intervals and some destinations are approximate. The PGM matrix uses Amber addresses. CC 119 transpose, CC 122 Local Control and Sub 37 SysEx import are outside this chart. The independent SMK controller has its own routing.|Usamos las asignaciones publicadas cuando hay equivalencia. Los rangos de LFO, divisiones, intervalos de bend y algunos destinos son aproximados. La matriz PGM usa direcciones Amber. Quedan fuera CC 119 de transposición, CC 122 Local Control e importación SysEx del Sub 37. El controlador independiente del SMK tiene sus propias rutas."""
def translated(page,lang):
 i=['en','es'].index(lang)
 d={k:v[i] for k,*v in (x.split('|') for x in phrases.splitlines())}
 paragraphs=re.findall(r'<p>(.*?)</p>',page)
 divisions=re.search('Amber é (4, .*?)\\. Ponto',page)[1]
 for a,b in zip(paragraphs,body.splitlines(),strict=True):
  d[a]=b.split('|')[i].format(div=divisions)
 return re.sub('|'.join(map(re.escape,sorted(d,key=len,reverse=True))),lambda m:d[m[0]],page).replace('lang="pt-BR"',f'lang="{lang}"').replace('href="index.html"',f'href="index.html?lang={lang}"').replace('resson[aâ]ncia','ress?on[aâ]ncia')
