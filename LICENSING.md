# Licenças e proveniência

O firmware combinado e as ferramentas GPL seguem a [GPL-3.0-only](LICENSE). Permanecem os cabeçalhos de autoria e as licenças específicas de cada arquivo. O DSP derivado do KONSEQUENT mantém a [MPL-2.0](smk/firmware/src/konsequent/LICENSE-MPL-2.0) nos arquivos correspondentes de ambos os alvos.

- [SMKSYNTH](notices/SMKSYNTH/LICENSING.md) e [histórico da plataforma](notices/lab-licensing.md). Esses documentos descrevem também outros produtos e versões anteriores. Menções a baterias, padrões e outros motores nesses registros são históricas.
- [fm1-base](notices/fm1-base/LICENSING.md), [NOTICE](notices/fm1-base/NOTICE), [BSP](notices/fm1-base/bsp/LICENSING.md) e [textos das licenças](notices/fm1-base/LICENSES/).
- [Terminus](notices/Terminus-LICENSE.txt) sob SIL OFL 1.1. Componentes do SDK usados no empacotamento constam dos avisos de origem e da [Apache 2.0](notices/fm1-base/LICENSES/Apache-2.0.txt). O SDK deve ser obtido separadamente para recompilar.
- Mantenha a fonte correspondente, os avisos e as instruções de compilação junto de cada versão binária. Não se distribui aqui o firmware original da M-VAVE ou o banco de fábrica do instrumento de referência.

## Coleção e materiais do site

Marcus Padrini criou e selecionou os 64 timbres e os oito favoritos. Os dados da coleção acompanham o firmware e o simulador desta distribuição. O projeto não incorpora o banco de fábrica do instrumento de referência. O firmware é distribuído sob a GPL-3.0-only, sem restrições adicionais de uso comercial.

A marca Amber 37, as imagens conceituais e as gravações de comparação têm finalidade editorial. A licença do código não concede autorização para representar o projeto ou sugerir endosso. Para a reutilização separada de timbres, imagens, gravações ou marca, consulte os créditos e o autor. Veja os [créditos](CREDITS.md).

## USB MIDI Host · Beta 4

Em smk/firmware e fm1/firmware, src/usb_host.c, src/usb_host_desc.h e hal/host_phy.h preservam MPL-2.0, os créditos e a identificação das adaptações. O [NOTICE](NOTICE) registra a origem e a permissão para o port do BSP. A licença dos fontes originais do Melodee permanece inalterada. [Texto MPL-2.0](web/credits/notices/LICENSE-MPL-2.0.txt).
