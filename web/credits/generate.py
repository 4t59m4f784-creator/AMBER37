"""Run python3 web/credits/generate.py after editing shared credits or approved URLs.
Static output only. Never enables publication or changes installer code or downloads.
"""
from html import escape
from pathlib import Path
from urllib.parse import urlsplit
import re

HERE = Path(__file__).resolve().parent
WEB = HERE.parent
PUBLIC_BASE = 'https://4t59m4f784-creator.github.io/AMBER37/'
SOURCE_URL = 'https://github.com/4t59m4f784-creator/AMBER37/tree/beta-4'
for url in (PUBLIC_BASE, SOURCE_URL):
    if url and (urlsplit(url).scheme != 'https' or not urlsplit(url).netloc):
        raise ValueError(url)
if PUBLIC_BASE and not PUBLIC_BASE.endswith('/'):
    raise ValueError('PUBLIC_BASE must end with /')

pages = ['index.html','en.html','es.html']
langs = ['pt','en','es']
locales = ['pt-BR','en','es']
og = ['pt_BR','en_US','es_ES']
github = 'https://github.com/'
projects = {
    'JIANT':'juanjiant-bit/JIANT', 'Snoop37':'genkigenki/sloop-fm1/blob/snoop37/firmware/src/smk_daw.h',
    'fm1-to-smk37':'genkigenki/fm1-to-smk37', 'fm1_open':'m-vave/fm1_open',
    'KONSEQUENT 37':'swtdr34mz-afk/Konsequent-37',
    'SMKSYNTH':'4t59m4f784-creator/SMKSYNTH/tree/646125d66eb83f9ede89b0a6d2d0cc42137597ee',
    'OberVave':'zvenson/obervave', 'Dinghy':'zvenson/dinghy',
    'Felucca':'hugelton/Felucca', 'felucca-bsp':'hugelton/felucca-bsp/tree/bf64799aec26bf617eefb67b8515357ba3b5d503',
    'SLOOP':'isod89/sloop-fm1', 'GenkiGenki':'https://genkigenki.github.io/smk37/',
    'smk37':'genkigenki/smk37/tree/bf94853f7f28cdecfae044057962fa9a2821b773',
    'fm1-base':'charlesvestal/fm1-base/tree/1842e0b8ba8210474712ef7a00f8c50e0c84411a',
    'Optimist':'w0ts/optimist', 'Skiff':'illuminus5/skiff', 'Melodee':'keremimo/melodee',
    'fm-static':'seajaysec/fm-static','tonitor-smk37':'nzimas/tonitor-smk37',
    'SDK AC79':'https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK',
    'Terminus':'retro-vault/font-vault','micro-ecc':'kmackay/micro-ecc',
    'velocity':'swtdr34mz-afk/Konsequent-37/commit/e594152764a62388c3b6c9f14661283e749367ee',
    'Sub 37':'https://cdn.inmusicbrands.com/Moog/BackOffice/SUB_37_MANUAL_v1.1_0.pdf#page=52'
}
def link(url,text):
    return f'<a href="{escape(url,quote=True)}">{text}</a>'

def project(key):
    url=projects[key]
    return link(url if url.startswith('https:') else github+url,key)

def t(pt,en,es):
    return (pt,en,es)[i]

def credits_nav(prefix):
    return '<nav class="credit-nav" aria-label="'+full+'">'+' '.join(
        link(prefix+page+fragment,label) for fragment,label in [('',full),('#licencas',licenses),('#codigo',source)])+'</nav>'

def shared():
    team=t('e colaboradores','and contributors','y colaboradores')
    return [
      (t('Síntese','Synthesis','Síntesis'),[
        ('KONSEQUENT 37','swtdr34mz',t(
          'O núcleo de síntese que deu origem ao trabalho no KONSEQUENT DSP LAB.',
          'The synthesis engine that started the work in the KONSEQUENT DSP LAB.',
          'El motor de síntesis que dio origen al trabajo en KONSEQUENT DSP LAB.'))]),
      (t('Plataforma e efeitos','Platform and effects','Plataforma y efectos'),[
        ('SMKSYNTH','Marcus Padrini '+team,t('Plataforma, integração dos efeitos e modo controlador MIDI dos SMK.','Platform, effects integration and the SMK MIDI controller mode.','Plataforma, integración de efectos y modo controlador MIDI de los SMK.')),
        ('OberVave','zvenson',t('Chorus estéreo, delay ping-pong e reverb plate, via SMKSYNTH.','Stereo chorus, ping-pong delay and plate reverb, via SMKSYNTH.','Chorus estéreo, delay ping-pong y reverb de placas, a través de SMKSYNTH.')),
        ('Dinghy','zvenson',t('Integração da plataforma embarcada.','Embedded platform integration.','Integración de la plataforma embebida.'))]),
      (t('Hardware e ferramentas','Hardware and tools','Hardware y herramientas'),[
        ('Felucca + felucca-bsp','Leo Kuroshita / Hügelton Instruments '+team,t('Suporte ao hardware e drivers de rádio dos SMK.','Hardware support and SMK radio drivers.','Soporte de hardware y controladores de radio de los SMK.')),
        ('GenkiGenki','M. Geisler '+team,t('Suporte ao SMK-37 e adaptações do leitor de pacotes e do protocolo MIDI de Leo Kuroshita.','SMK-37 support and adaptations of Leo Kuroshita’s package reader and MIDI protocol.','Soporte para SMK-37 y adaptaciones del lector de paquetes y del protocolo MIDI de Leo Kuroshita.'))]),
      (t('Conectividade e infraestrutura','Connectivity and infrastructure','Conectividad e infraestructura'),[
        ('Melodee','Adrien Tibi / Kerem Kilic',t('Entrada e saída USB MIDI Host via felucca-bsp.','USB MIDI Host input and output via felucca-bsp.','Entrada y salida USB MIDI Host a través de felucca-bsp.')),
        ('fm1-base','Charles Vestal '+team,t('Rádio no modo controlador dos SMK e referência para os níveis da bateria do FM-1.','Radio stacks for SMK controller mode and reference thresholds for the FM-1 battery meter.','Radio para el modo controlador de los SMK y referencia para los niveles de batería del FM-1.')),
        ('Optimist','Henri David',t('Base do Bluetooth MIDI e do Wi-Fi dos SMK.','Foundation for Bluetooth MIDI and Wi-Fi on the SMK models.','Base del Bluetooth MIDI y del Wi-Fi de los SMK.')),
        ('SLOOP','isod89 '+team,t('Infraestrutura herdada de USB e atualização.','Inherited USB and update infrastructure.','Infraestructura heredada de USB y actualización.'))])]

def community():
    headline=t('Uma comunidade por trás de cada nota.','A community behind every note.','Una comunidad detrás de cada nota.')
    intro=t('O Amber 37 nasceu do trabalho de uma comunidade de desenvolvedores que ampliou as possibilidades dos instrumentos M-VAVE. Ao compartilhar código, ferramentas e conhecimento, esses autores abriram caminho para novas experiências musicais.',
        'Amber 37 grew out of the work of a community of developers who expanded what M-VAVE instruments can do. By sharing code, tools and knowledge, they opened the door to new musical experiences.',
        'Amber 37 nació del trabajo de una comunidad de desarrolladores que amplió las posibilidades de los instrumentos M-VAVE. Al compartir código, herramientas y conocimientos, abrieron el camino a nuevas experiencias musicales.')
    thanks=t('A todos os desenvolvedores que compartilharam seu trabalho e ajudaram a tornar este instrumento possível, nosso muito obrigado.',
        'Our heartfelt thanks to all the developers who shared their work and helped make this instrument possible.',
        'Muchas gracias a todos los desarrolladores que compartieron su trabajo e hicieron posible este instrumento.')
    out=[f'<section class="community page block" id="comunidade"><div class="community-intro"><h2>{headline}</h2><p>{intro}</p></div>']
    for heading,rows in shared():
        out.append(f'<div class="credit-group"><h3>{heading}</h3><dl>')
        for key,author,desc in rows:
            title=' + '.join(project(k) for k in key.split(' + '))
            out.append(f'<dt>{title} <span>· {author}</span></dt><dd>{desc}</dd>')
        out.append('</dl></div>')
    out.append(f'<p class="thanks">{thanks}</p>'+credits_nav('credits/')+'</section>')
    return '\n'.join(out)

PROFILES = (
    ('YouTube', 'https://www.youtube.com/@MarcusPadrini',
     '<path fill="currentColor" stroke="none" fill-rule="evenodd" d="M12 4C2 4 1 4.4 1 12s1 8 11 8 11-.4 11-8-1-8-11-8ZM10 8.5v7l6-3.5Z"/>'),
    ('Instagram', 'https://www.instagram.com/marcuspadrini/',
     '<rect x="2.5" y="2.5" width="19" height="19" rx="5.5" stroke-width="2"/>'
     '<circle cx="12" cy="12" r="4.5" stroke-width="2"/>'
     '<circle cx="17.8" cy="6.3" r="1.3" fill="currentColor" stroke="none"/>'),
)

def profiles(place):
    links=[]
    for name,url,graphic in PROFILES:
        label=t(f'{name} de Marcus Padrini (abre em nova aba)',
                f'Marcus Padrini on {name} (opens in a new tab)',
                f'{name} de Marcus Padrini (se abre en una pestaña nueva)')
        icon=f'<svg viewBox="0 0 24 24" aria-hidden="true" focusable="false">{graphic}</svg>'
        external='<svg class="outbound" viewBox="0 0 24 24" aria-hidden="true" focusable="false"><use href="#arrow"/></svg>'
        content={'story':icon+name+external, 'footer':icon, 'credit':name}[place]
        links.append(f'<a href="{url}" target="_blank" rel="noopener noreferrer" '
                     f'aria-label="{label}">{content}</a>')
    return '<span class="profiles">'+' '.join(links)+'</span>'

def author_story():
    intro=t('Compartilho minhas experiências com sintetizadores, projetos musicais e tecnologia também no YouTube e no Instagram.',
            'I also share my experiences with synthesizers, music projects and music technology on YouTube and Instagram.',
            'También comparto mis experiencias con sintetizadores, proyectos musicales y tecnología musical en YouTube e Instagram.')
    return f'<div class="author-note"><p>{intro}</p>{profiles("story")}</div>'


def detailed():
    gpl='GPL-3.0-only'
    mpl='MPL-2.0'
    def row(title,body,lic=''):
        return f'<section><h3>{title}</h3><p>{body}</p>'+ (f'<small>{lic}</small>' if lic else '')+'</section>'
    text=[row('Marcus Padrini · Amber 37'+profiles('credit'),t(
        'Direção musical, desenho dos controles, criação e curadoria de 64 timbres, seleção dos oito favoritos e testes nos instrumentos. ChatGPT e Codex, da OpenAI, auxiliaram na programação e revisão, automação MIDI, análise de áudio, documentação, imagens conceituais e ferramentas web.',
        'Musical direction, control design, creation and curation of 64 presets, selection of eight favorites and hands-on testing. OpenAI’s ChatGPT and Codex assisted with programming, review, MIDI automation, audio analysis, documentation, concept images and web tools.',
        'Dirección musical, diseño de controles, creación y selección de 64 sonidos, elección de los ocho favoritos y pruebas en los instrumentos. ChatGPT y Codex, de OpenAI, ayudaron en la programación y revisión, automatización MIDI, análisis de audio, documentación, imágenes conceptuales y herramientas web.'))]
    text.append(row(project('KONSEQUENT 37')+' · swtdr34mz',t(
        'C10 foi o ponto de partida local do laboratório, uma adaptação do motor original. A designação C10 é interna ao laboratório. O Amber manteve o ajuste de ',
        'C10 was the lab’s local adaptation of the original engine. The C10 designation is internal. Amber retained the upstream adjustment to ',
        'C10 fue la adaptación local del motor original que sirvió de punto de partida al laboratorio. C10 es una denominación interna. Amber conservó el ajuste de ')+project('velocity')+t(
        ' de swtdr34mz e desenvolveu calibração, expressão, sequenciador e armazenamento próprios.',
        ' by swtdr34mz and developed its own calibration, expression controls, sequencer and storage.',
        ' de swtdr34mz y desarrolló su propia calibración, controles de expresión, secuenciador y almacenamiento.'),
        mpl+' · konsequent.c, konsequent.h, band32.h, math_port.h, params_min.c, params_data.c, presets.c, presets.h'))
    text.append(row(project('SMKSYNTH')+' · Marcus Padrini '+t('e colaboradores','and contributors','y colaboradores'),t(
        'Base de plataforma, integração dos efeitos e modo controlador dos SMK. O Amber adaptou o painel, a troca de modo e a proteção de memória. A tabela MIDI também usou a documentação pública do ',
        'Platform, effects integration and SMK controller mode. Amber adapted the panel, mode switching and memory protection. The MIDI map also drew on the public documentation for the ',
        'Plataforma, integración de efectos y modo controlador de los SMK. Amber adaptó el panel, el cambio de modo y la protección de memoria. El mapa MIDI también tomó como referencia la documentación pública del ')+project('Sub 37')+'.',gpl))
    text.append(row(project('OberVave')+' · zvenson',t(
        'O chorus estéreo, o delay ping-pong e o reverb plate chegaram aos dois instrumentos pelo SMKSYNTH. A referência algorítmica do reverb é a estrutura em oito de Jon Dattorro (1997). O Amber acrescentou o delay analógico mono modulado e ligou os efeitos em série. A escolha do delay define a ordem.',
        'Stereo chorus, ping-pong delay and plate reverb reached both instruments through SMKSYNTH. Jon Dattorro’s figure-eight tank (1997) is the algorithmic reference for the reverb. Amber added a modulated mono analog delay and routed the effects in series. The delay selection determines the order.',
        'El chorus estéreo, el delay ping-pong y la reverb de placas llegaron a ambos instrumentos a través de SMKSYNTH. La estructura en ocho de Jon Dattorro (1997) es la referencia algorítmica de la reverb. Amber añadió el delay analógico mono modulado y conectó los efectos en serie. El tipo de delay determina el orden.'),
        gpl+' · obv_fx.h, amber_echo.h, fx_board.c<br>Delay mono → Chorus → Reverb<br>Chorus → Delay ping-pong → Reverb'))
    text.append(row(project('Dinghy')+' · zvenson / '+project('SLOOP')+' · isod89 '+t('e colaboradores','and contributors','y colaboradores'),t(
        'Dinghy integrou a base embarcada e as ferramentas de compilação. A plataforma herdou do SLOOP trabalho em USB e atualização. A tela do carregador de zvenson incorpora a ideia, as letras 5 × 7 e a sequência de exibição de illuminus5 em ',
        'Dinghy brought together the embedded platform and build tools. The platform inherited USB and update work from SLOOP. The loader screen by zvenson draws on the idea, 5 × 7 lettering and display sequence by illuminus5 in ',
        'Dinghy integró la plataforma embebida y las herramientas de compilación. La plataforma heredó de SLOOP parte del soporte USB y de actualización. La pantalla de carga de zvenson incorpora la idea, las letras de 5 × 7 y la secuencia de visualización de illuminus5 en ')+project('Skiff')+'.',gpl))
    text.append(row(project('Felucca')+' · Leo Kuroshita (@kurogedelic) / Hügelton Instruments '+t('e colaboradores','and contributors','y colaboradores'),t(
        'Base de hardware, tela, USB, memória flash e atualização. No FM-1, a entrada MIDI TRS usa a correção de ChanceTheMaker no Felucca Salt para um problema identificado por Kerem Kilic (keremimo). A pesquisa sobre interrupções do projeto ',
        'Hardware support, display, USB, flash storage and updates. FM-1 TRS MIDI input uses ChanceTheMaker’s Felucca Salt fix for an issue spotted by Kerem Kilic (keremimo). Interrupt findings from ',
        'Soporte de hardware, pantalla, USB, memoria flash y actualización. La entrada MIDI TRS del FM-1 usa la corrección de ChanceTheMaker en Felucca Salt para un problema detectado por Kerem Kilic (keremimo). El análisis de interrupciones de ')+project('Melodee')+t(' e a proposta de Steve Pinkham (spinkham) são referências da plataforma.',' and Steve Pinkham’s (spinkham) proposal informed the platform.',' y la propuesta de Steve Pinkham (spinkham) sirvieron de referencia para la plataforma.'),gpl))
    text.append(row('M. Geisler / '+project('GenkiGenki')+' · '+project('smk37'),t(
        'Adaptação para o SMK-37 e ferramentas. O leitor de pacotes e o protocolo MIDI do instalador têm autoria de Leo Kuroshita e adaptações de GenkiGenki. O Amber valida identidade e pacote e controla a retomada. O modo controlador segue convenções de '+project('Snoop37')+' de Geisler. Seu driver MIDI UART TX chegou pelo ',
        'SMK-37 port and tools. Leo Kuroshita wrote the installer’s package reader and MIDI protocol, adapted by GenkiGenki. Amber checks device and package identities and handles recovery. Controller mappings follow Geisler’s '+project('Snoop37')+' conventions. His MIDI UART TX driver came through ',
        'Adaptación al SMK-37 y herramientas. Leo Kuroshita creó el lector de paquetes y el protocolo MIDI del instalador, adaptados por GenkiGenki. Amber verifica la identidad y el paquete y gestiona la reanudación. El controlador sigue las convenciones de '+project('Snoop37')+' de Geisler. Su controlador MIDI UART TX llegó a través de ')+project('tonitor-smk37')+' (nzimas).',gpl+' · package.js, protocol.js, smk_midi_mode.h, smk_uart_tx.h · '+project('fm1-to-smk37')))
    text.append(row(project('fm1-base')+' · Charles Vestal '+t('e colaboradores','and contributors','y colaboradores')+' / '+project('felucca-bsp')+' · Leo Kuroshita '+t('e colaboradores','and contributors','y colaboradores'),t(
        'Os níveis do indicador de bateria do FM-1 seguem a referência de plat_fm1.c. Exclusivamente no modo controlador dos SMK, o Amber usa a camada de rádio e as implementações de BLE MIDI e Wi-Fi do fm1-base. Do BSP vêm o relógio, os registradores, a calibração de RF e os drivers de Bluetooth LE e Wi-Fi. O FM-1 usa a base de hardware herdada do Felucca e não inclui esse modo controlador.',
        'The FM-1 battery meter uses the thresholds documented in plat_fm1.c. Only SMK controller mode uses the radio layer and BLE MIDI and Wi-Fi implementations from fm1-base. The BSP provides clock support, registers, RF calibration and Bluetooth LE and Wi-Fi drivers. The FM-1 uses the hardware platform inherited from Felucca and does not include this controller mode.',
        'El indicador de batería del FM-1 utiliza los umbrales de plat_fm1.c. Solo el modo controlador de los SMK usa la capa de radio y las implementaciones de BLE MIDI y Wi-Fi de fm1-base. El BSP aporta el reloj, los registros, la calibración de RF y los controladores Bluetooth LE y Wi-Fi. El FM-1 usa la base de hardware heredada de Felucca y no incluye este modo controlador.'),
        mpl+' · radio.c, bt_own.c, wifi_own.c, plat_lock.c · Apache-2.0 · fm1_rf_cal.h, ble_rf_tables_v15.h, fm1_wifi_wlc.h'))
    text.append(row('Charles Vestal / Leo Kuroshita',t(
        'Nos SMK, o Amber adapta a rotina de fm1_sys.h do BSP para alimentar o rádio.',
        'The SMK radio power supply uses an adaptation of the power configuration in the BSP’s fm1_sys.h.',
        'La alimentación de la radio de los SMK usa una adaptación de la configuración eléctrica de fm1_sys.h del BSP.'),
        gpl+' · smk_radio_power.h'))
    text.append(row(project('Optimist')+' · Henri David (hdavid)',t(
        'Origem das pilhas e dos drivers de rádio usados via fm1-base e BSP. O suporte inclui MIDI por Bluetooth LE, Wi-Fi em modo estação e ponto de acesso. A integração dos SMK acrescenta o transporte RTP-MIDI. Os avisos detalham as adaptações e os dados de inicialização da JieLi.',
        'Origin of the radio stacks and drivers used through fm1-base and the BSP. These support Bluetooth LE MIDI and Wi-Fi station and access point modes. The SMK integration adds RTP-MIDI transport. The notices detail the adaptations and JieLi initialization data.',
        'Origen de las pilas y los controladores de radio utilizados a través de fm1-base y el BSP. Incluyen MIDI por Bluetooth LE y Wi-Fi en modo estación y punto de acceso. La integración de los SMK añade el transporte RTP-MIDI. Los avisos detallan las adaptaciones y los datos de inicialización de JieLi.'),
        'GPL-3.0-only OR MPL-2.0 → MPL-2.0 · '+t('Arquivos específicos','Specific files','Archivos concretos')+' · MPL-2.0 AND Apache-2.0'))
    text.append(row('JieLi · '+project('SDK AC79')+' / '+project('Terminus')+' · Dimitar Toshkov Zhekov',t(
        'A compilação usa as ferramentas externas pi32v2. O empacotamento utiliza componentes do SDK da Zhuhai JieLi Technology. Os avisos do BSP também identificam a origem das tabelas de rádio da M-VAVE ('+project('fm1_open')+'). Os glifos do display vêm de ter-u16n.bdf, reempacotados para o Amber.',
        'The build uses external pi32v2 tools. Packaging uses SDK components from Zhuhai JieLi Technology. The BSP notices also document the origin of M-VAVE radio tables ('+project('fm1_open')+'). Display glyphs come from ter-u16n.bdf, repacked for Amber.',
        'La compilación usa las herramientas externas pi32v2. Los paquetes usan componentes del SDK de Zhuhai JieLi Technology. Los avisos del BSP también documentan el origen de las tablas de radio de M-VAVE ('+project('fm1_open')+'). Los glifos de pantalla proceden de ter-u16n.bdf, reempaquetados para Amber.'),
        'Apache-2.0 · SDK AC79 / SIL OFL 1.1 · Terminus'))
    text.append(row(project('Melodee')+' · Adrien Tibi / Recursive Field Instruments · Kerem Kilic / Ellic Studio',t(
        'USB MIDI Host nos dois instrumentos, adaptado do felucca-bsp. Adrien desenvolveu a enumeração e a entrada, Kerem trabalhou na saída e recuperação. A camada física inclui código de Leo Kuroshita. As revisões estão no NOTICE.',
        'USB MIDI Host on both instruments, adapted from felucca-bsp. Adrien developed enumeration and input. Kerem contributed output and recovery. The physical layer includes code by Leo Kuroshita. See NOTICE for revisions.',
        'USB MIDI Host en ambos instrumentos, adaptado de felucca-bsp. Adrien desarrolló la enumeración y la entrada. Kerem contribuyó a la salida y la recuperación. La capa física incluye código de Leo Kuroshita. Las revisiones figuran en NOTICE.'),
        'MPL-2.0 · usb_host.c, usb_host_desc.h, host_phy.h'))
    text.append(row(t('Antecedentes e escopo','Background and scope','Antecedentes y alcance'),t(
        'Os avisos preservam também a história de outros firmwares. O instalador de Chris Farrell (@seajaysec) em ',
        'The notices also preserve the history of other firmware projects. The installer by Chris Farrell (@seajaysec) in ',
        'Los avisos conservan también la historia de otros firmwares. El instalador de Chris Farrell (@seajaysec) en ')+project('fm-static')+t(
        ' faz parte dessa história. Nesta beta, o USB Device vem da plataforma Felucca e o instalador deriva de smk37. Preservamos o aviso BSD de Kenneth MacKay para ',
        ' is part of that history. In this beta, USB Device comes from the Felucca platform and the installer derives from smk37. We retain Kenneth MacKay’s BSD notice for ',
        ' forma parte de esa historia. En esta beta, USB Device procede de la plataforma Felucca y el instalador deriva de smk37. Conservamos el aviso BSD de Kenneth MacKay para ')+project('micro-ecc')+t(
        ' por constar nos avisos do fm1-base. A configuração MIDI não habilita o áudio Bluetooth clássico.',
        ' as included in the fm1-base notices. The MIDI configuration does not enable classic Bluetooth audio.',
        ' por figurar en los avisos de fm1-base. La configuración MIDI no activa el audio Bluetooth clásico.')))
    text.append(row('Juan Ignacio Antonucci (Juan Jiant) · '+project('JIANT'),t(
        'O arquivo de interrupções preserva o crédito por trechos de tratamento de falhas. O processamento em dois núcleos permaneceu desativado na Beta 1.',
        'The interrupt header retains credit for portions of the fault handling code. Dual-core processing remained disabled in Beta 1.',
        'El archivo de interrupciones conserva el crédito por partes del código de gestión de fallos. El procesamiento en dos núcleos permaneció desactivado en la Beta 1.'),
        gpl+' · fm1_irq.h'))
    return '\n'.join(text)

def documents():
    items=[
      ('GPL-3.0-only','LICENSE'),('MPL-2.0','LICENSE-MPL-2.0'),
      ('Apache-2.0','fm1-base-LICENSES-Apache-2.0'),('SIL OFL 1.1 · Terminus','Terminus-LICENSE'),
      ('BSD-2-Clause · micro-ecc','fm1-base-LICENSES-BSD-2-Clause-micro-ecc'),
      ('Amber 37',['CREDITS','LICENSING','USB-Host-NOTICE']),('KONSEQUENT DSP LAB',['lab-credits','lab-licensing']),
      ('SMKSYNTH',['SMKSYNTH-CREDITS','SMKSYNTH-LICENSING']),
      ('fm1-base',['fm1-base-CREDITS','fm1-base-LICENSING','fm1-base-NOTICE']),
      ('felucca-bsp',['fm1-base-bsp-LICENSING','fm1-base-bsp-NOTICE'])]
    assert {key+'.txt' for _,keys in items for key in ([keys] if isinstance(keys,str) else keys)}=={p.name for p in (HERE/'notices').glob('*.txt')}
    def doc(name,keys):
        if isinstance(keys,str):
            return link('notices/'+keys+'.txt',name)
        return name+' · '+' / '.join(link('notices/'+k+'.txt',k.split('-')[-1].upper()) for k in keys)
    return '\n'.join('<li>'+doc(*item)+'</li>' for item in items)

def preview(alt, prefix=''):
    image=escape((PUBLIC_BASE or prefix)+'assets/amber37-preview.jpg')
    return f"""<meta property="og:image" content="{image}">
<meta property="og:image:type" content="image/jpeg">
<meta property="og:image:width" content="1200">
<meta property="og:image:height" content="720">
<meta property="og:image:alt" content="{alt}">
<meta name="twitter:image" content="{image}">
<meta name="twitter:image:alt" content="{alt}">"""

def metadata(section=''):
    root=PUBLIC_BASE+section if PUBLIC_BASE else ''
    urls=[root if root and f=='index.html' else root+f for f in pages]
    result=[f'<link rel="canonical" href="{urls[i]}">']
    for l,f in zip(['pt-BR','en','es','x-default'],urls+urls[:1]):
        result.append(f'<link rel="alternate" hreflang="{l}" href="{f}">')
    if PUBLIC_BASE:
        result.append(f'<meta property="og:url" content="{urls[i]}">')
    result.extend(f'<meta property="og:locale:alternate" content="{v}">' for v in og if v!=og[i])
    return '\n'.join(result)

def details_page(main):
    statement=main.split('<!-- /credit-nav -->')[-1].split('</div></footer>')[0].strip()
    summary=t('Autoria, fontes e licenças do Amber 37 Beta 4.','Contributors, sources and licenses for Amber 37 Beta 4.','Autoría, fuentes y licencias de Amber 37 Beta 4.')
    policy=t('O conjunto do firmware e as ferramentas GPL seguem a GPL-3.0-only. Cada arquivo conserva sua licença e seus avisos. Os timbres, favoritos, gravações, imagens e a marca são materiais distintos do código. Esta página não altera suas condições de uso. Os documentos abaixo preservam os textos originais.',
             'The combined firmware and GPL tools are licensed under GPL-3.0-only. Individual files retain their licenses and notices. Presets, favorites, recordings, images and branding are separate from the code. This page does not change their terms of use. The documents below preserve the original texts.',
             'El firmware en su conjunto y las herramientas GPL se distribuyen bajo GPL-3.0-only. Cada archivo conserva su licencia y sus avisos. Sonidos, favoritos, grabaciones, imágenes y marca son materiales distintos del código. Esta página no modifica sus condiciones de uso. Los documentos conservan los textos originales.')
    alt=main.split('property="og:image:alt" content="')[1].split('"')[0]
    status=link(SOURCE_URL,source+' · Beta 4') if SOURCE_URL else t(
        'O repositório AMBER37 é privado. O código-fonte correspondente aos três pacotes FACTORY ainda não está disponível ao público.',
        'The AMBER37 repository is private. Corresponding source for the three FACTORY packages is not yet publicly available.',
        'El repositorio AMBER37 es privado. El código fuente correspondiente a los tres paquetes FACTORY aún no está disponible para el público.')
    switch=' '.join(f'<a hreflang="{loc}" href="{f}"'+(' aria-current="page"' if f==page else '')+'>'+l.upper()+'</a>' for loc,l,f in zip(locales,langs,pages))
    back=link('../'+page+'#comunidade','← Amber 37')
    return f'''<!doctype html>
<html lang="{locales[i]}"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Amber 37 — {full}</title><meta name="description" content="{summary}">
<meta property="og:type" content="website"><meta property="og:site_name" content="Amber 37">
<meta property="og:title" content="Amber 37 — {full}"><meta property="og:description" content="{summary}">
<meta property="og:locale" content="{og[i]}"><meta name="twitter:card" content="summary_large_image">
{preview(alt,'../')}
<meta name="twitter:title" content="Amber 37 — {full}"><meta name="twitter:description" content="{summary}">
{metadata('credits/')}
<link rel="icon" href="../assets/sinal.svg"><link rel="stylesheet" href="../assets/estilo.css">
<link rel="stylesheet" href="../assets/escuta.css"><link rel="stylesheet" href="community.css">
</head><body class="ledger">
<header class="page"><a class="brand" href="../{page}"><img src="../assets/amber37.svg" alt="Amber 37"></a>
<nav class="langs" aria-label="{t('Idioma','Language','Idioma')}">{switch}</nav></header>
<main class="page"><div class="cap"><i class="bands"></i> Amber 37 / Beta 4</div>
<h1>{full}</h1>{credits_nav('')}
<div class="entries">{detailed()}</div>
<section id="licencas"><h2>{licenses}</h2><p>{policy}</p><ul>{documents()}</ul></section>
<section id="codigo"><h2>{source}</h2><p>{status}</p>
<p>Beta 4 · SMK-37 Pro / Elite R99 · FM-1 F30<br><code>AMBER37 · R99 / F30 · 19877 / 19878</code></p></section>
{back}</main>
<footer class="page"><div class="credits">{credits_nav('')}{statement}</div></footer>
<script src="language.js"></script></body></html>
'''

def replace_block(html,key,content):
    start,end=f'<!-- {key} -->',f'<!-- /{key} -->'
    if html.count(start)!=1 or html.count(end)!=1:
        raise ValueError(key)
    return html.split(start)[0]+start+'\n'+content+'\n'+end+html.split(end)[1]

installer=[]
for i,page in enumerate(pages):
    full=t('Créditos completos','Full credits','Créditos completos')
    licenses=t('Licenças','Licenses','Licencias')
    source=t('Código-fonte','Source code','Código fuente')
    path=WEB/page
    html=path.read_text()
    if '<!-- seo -->' not in html:
        html=html.replace('<meta property="og:type"','<!-- seo --><!-- /seo -->\n<meta property="og:type"')
    html=replace_block(html,'seo',metadata())
    alt=t('Amber 37 sobre o SMK branco com laterais de nogueira e pads âmbar',
          'Amber 37 above a white SMK with walnut sides and amber pads',
          'Amber 37 sobre el SMK blanco con laterales de nogal y pads ámbar')
    html=replace_block(html,'preview',preview(alt))
    html=replace_block(html,'community',community())
    html=replace_block(html,'credit-nav',credits_nav('credits/'))
    html=replace_block(html,'author-story',author_story())
    html=replace_block(html,'author-footer',profiles('footer'))
    path.write_text(html)
    (HERE/page).write_text(details_page(html))
    installer.append(f'<div data-language="{langs[i]}">'+link('../'+page,'← Amber 37')+credits_nav('../credits/')+'</div>')
p=WEB/'install/index.html'
p.write_text(replace_block(p.read_text(),'credit-nav','\n'.join(installer)))

# Link previews are fetched without JavaScript. Keep shared tool URLs language-neutral.
for route,title in {
    'install/':'Amber 37 · Beta 4 · Web Installer',
    'manual/':'Amber 37 · Manual',
    'manual/midi.html':'Amber 37 · Mapa MIDI',
    'manual/midi-en.html':'Amber 37 · MIDI chart',
    'manual/midi-es.html':'Amber 37 · Mapa MIDI',
    'librarian/':'Amber 37 · Librarian',
    'simulator/':'Amber 37 · Simulator',
}.items():
    p=WEB/(route+'index.html' if route.endswith('/') else route)
    tags=f"""<meta property="og:type" content="website">
<meta property="og:site_name" content="Amber 37">
<meta property="og:url" content="{escape(PUBLIC_BASE+route)}">
<meta property="og:title" content="{title}">
<meta property="og:description" content="M-VAVE SMK-37 Pro · SMK-37 Elite · FM-1">
<meta name="twitter:card" content="summary_large_image">
{preview('Amber 37 · SMK-37','../')}"""
    html=p.read_text()
    if '<head>' not in html:
        html=html.replace('<meta charset=', '<head><meta charset=', 1).replace('<header>', '</head><header>', 1)
    if '<!-- preview -->' not in html:
        html=html.replace('</title>','</title>\n<!-- preview --><!-- /preview -->',1)
    p.write_text(replace_block(html,'preview',tags))
