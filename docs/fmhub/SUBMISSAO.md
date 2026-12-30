# Amber 37 no The Firmware Hub

[Formulário](https://thefirmwarehub.com/submit/) · [Regras do catálogo](https://thefirmwarehub.com/fmhub.md) · [Validador](https://thefirmwarehub.com/kb/#fmhub) · [Manifesto](../../fmhub.json) · [Beta 4](https://github.com/4t59m4f784-creator/AMBER37/releases/tag/v1.0.0-beta.4)

Um único repositório reúne o FM-1 e o SMK-37 Pro e Elite. O cartão principal descreve o FM-1. O bloco `smk37` traz a descrição e a imagem dos teclados, o instalador e o manual. As imagens mostram a tela PLAY do tema Bronze com A01 WELCOME LADDER. O tema padrão do SMK continua sendo Classic.

| FM-1 | SMK-37 Pro e Elite |
| --- | --- |
| ![FM-1 com o tema Bronze](fm1.png) | ![SMK-37 com o tema Bronze](smk37.png) |

## Formulário em inglês

Selecione **M-VAVE FM-1** e **Open source** para o cadastro compartilhado. O formulário aceita um dispositivo por vez e informa que o reenvio do mesmo repositório atualiza o pedido. Solicite a inclusão dos dois cartões na nota ao revisor. Abaixo estão também as respostas específicas para SMK-37 caso o Hub as solicite.

| Campo | Valor |
| --- | --- |
| Repository | https://github.com/4t59m4f784-creator/AMBER37 |
| Name of the firmware | Amber 37 |
| Your name | Marcus Padrini |
| Your address | Inserir o e-mail de contato diretamente no formulário. |
| Licence | GPL-3.0-only |
| Category | Synth |
| FM-1 identity | `FM-1_19878` |

**How you tested it · FM-1**

> I installed Amber 37 Beta 4 (F30) on a physical FM-1 from the official V015 firmware and successfully returned to V015. We also tested the upgrade from Amber F29 to F30 on hardware. The module reported FM-1_19878 over USB. All 128 preset slots and eight favorites matched the backup after the upgrade. USB MIDI clock reception was tested at 120, 160 and 80 BPM.

**Anything Sven should know**

> Hi Sven, please list Amber 37 for both FM-1 and SMK-37 Pro/Elite. They share one repository, with separate packages and card images. Amber is an independent virtual analog synth inspired by the Moog Sub 37. I developed it from a local adaptation of KONSEQUENT 37 by swtdr34mz, using SMKSYNTH as a platform. Thank you for OberVave and Dinghy. Their effects and embedded work helped make this project possible. Full credits and source links are in CREDITS.md.
>
> Please use our model-aware installer for the keyboards. For FM-1, please review package routing before enabling one-click installs. Amber37-Beta4-fm1-FACTORY.fwsc is for first installation from stock V015 only. It replaces user data. The MFLASHER-UPDATE files are for manual upgrades from supported Amber versions only. Neither file is a universal installer. Users of unrelated firmware should restore stock first. Please link to our installer if these restrictions cannot be enforced.
>
> https://4t59m4f784-creator.github.io/AMBER37/install/?lang=en
>
> I also tested stock V016 to R99 and back on a physical SMK-37 Pro. The Elite has a dedicated R99 package. Previous versions were tested by the community on Elite. This release was checked in software for Elite.

**How you tested it · SMK-37**

> I installed Amber 37 Beta 4 (R99) on a physical SMK-37 Pro from the official V016 firmware and successfully returned to V016. We also tested an upgrade from R98 on a Pro. It reported SMK-37 Pro_19877 over USB. All 128 preset slots and eight favorites matched the backup after the upgrade. We checked the separate Elite R99 build in software.

## Verificações da Beta 4

- A [release](https://github.com/4t59m4f784-creator/AMBER37/releases/tag/v1.0.0-beta.4) é um pré-lançamento. O código correspondente está na tag, com [instruções de compilação](../BUILD.md), [licença](../../LICENSE), [atribuições](../../CREDITS.md) e [licenças dos componentes](../../LICENSING.md). Um simulador web próprio acompanha o projeto. Não há distribuição de Vibe nativa para VIBE FM.
- O autor confirmou a origem e a distribuição dos 64 timbres sintetizados, oito favoritos e gravações comparativas do site, incluindo os WAVs A02, A08 e A13. O firmware não contém o banco de fábrica do Sub 37. O campo `sounds` documenta a origem e não altera licenças.
- As duas imagens são PNGs de 240 × 240 do painel renderizado. O [simulador](https://4t59m4f784-creator.github.io/AMBER37/simulator/?lang=en), a [Librarian](https://4t59m4f784-creator.github.io/AMBER37/librarian/?lang=en), os [guias rápidos](https://4t59m4f784-creator.github.io/AMBER37/en.html#quick-guides), o [manual](https://4t59m4f784-creator.github.io/AMBER37/manual/?lang=en) e o [instalador](https://4t59m4f784-creator.github.io/AMBER37/install/?lang=en) estão disponíveis em inglês.
- O [catálogo do Hub](https://thefirmwarehub.com/catalog.json) de 30/12/2026 às 12h04 UTC não registrava colisão direta, de faixa ou de reserva para `FM-1_19878`. O verificador de identidades do Hub se aplica ao FM-1. Os nomes abaixo são os produtos lidos dos pacotes. Os IDs USB são 1209:0001 para a aplicação e 1209:0002 para o loader.
- Os seis pacotes da release tiveram SHA-256, identidade e CRCs de cabeçalho, flash e loader verificados. A tabela mostra os tamanhos de `ota.bin` em bytes. Na coluna de atualização, os arquivos são os curtos, exclusivos do M-Flasher.

| Produto | FACTORY | MFLASHER-UPDATE |
| --- | ---: | ---: |
| `FM-1_19878` | 9.112 | 9.112 |
| `SMK-37 Pro_19877` | 10.212 | 10.699 |
| `SMK-37 Elite_19877` | 10.216 | 10.833 |

- O [mapa do FM-1](../../fm1/firmware/hal/fm1_flash_map.h) aceita 0x856014 e 0xB36014 na aplicação e no loader. O segundo chip foi verificado em software. O [mapa do SMK](../../smk/firmware/hal/fm1_flash_map.h) aceita 0xEB6014 e 0x856014.
- Marcus Padrini confirmou instalação e retorno ao original no Pro e no FM-1. A [bancada](../BETA.md) também validou as atualizações dentro do Amber. Os testes de interrupção foram feitos em software. Não se afirma instalação direta sobre outro firmware de terceiros, teste físico de interrupção, nem validação pelo instalador do próprio Hub. A entrada a partir de outro firmware requer retorno prévio ao original. O revisor deve confirmar a rota do FM-1 antes de habilitar a instalação direta.
- Fazer backup antes de instalar. FACTORY substitui os dados. Para atualizar a partir das Betas 1 a 3, usar o instalador web ou o MFLASHER-UPDATE do modelo correto. Nunca usar os pacotes UPDATE exclusivos do instalador web no M-Flasher.

## Confirmação do catálogo

Após o envio, o autor abre o link de confirmação recebido por e-mail. O código exclusivo do Amber entra no campo `verify` na raiz de `fmhub.json` na branch padrão. Não registrar o endereço de e-mail nem o link privado de status no repositório. Depois, usar **Check again** na página de status e acompanhar a revisão do Hub. Verificar os dois cartões, os modelos e o destino dos botões de instalação.
