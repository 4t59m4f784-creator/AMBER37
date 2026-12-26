# Compilar e verificar

Use os scripts a partir da raiz. Cada modelo usa seu próprio diretório de compilação. Cada execução gera FACTORY e UPDATE com a mesma aplicação e carregadores distintos. Não execute os scripts genéricos de projetos anteriores para gerar esta beta.

## Dependências de firmware

- Linux x86-64, Git, Python 3.10 ou posterior, clang para os testes de host. Toolchain JieLi pi32v2 para Linux, versão de referência `jieli-linux-toolchains-20260730.1`. Veja [get_toolchain.sh](../smk/tools/get_toolchain.sh). Em plataforma diferente, `JIELI_EMULATOR` pode apontar para um executável local que aceite o binário Linux seguido de seus argumentos.
- [SDK AC79](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK), AC79NN_SDK_V1.2.1_2023-12-13. Aponte `AC79_SDK` para a raiz que contém `cpu/wl82/tools`. O script confere SHA-256 de uboot.boot, cfg_tool.bin e cfg/eq_cfg_hw.bin contra o manifesto em tools/build.py de cada placa.
- Para o rádio do SMK, use fm1-base no commit indicado e o submódulo bsp em `bf64799aec26bf617eefb67b8515357ba3b5d503`. A compilação rejeita revisões divergentes.

```sh
export JIELI_TOOLCHAIN=/caminho/jieli-linux-toolchains-20260730.1
export AC79_SDK=/caminho/fw-AC79_AIoT_SDK
mkdir -p scratch
git clone https://github.com/charlesvestal/fm1-base.git scratch/fm1-base
git -C scratch/fm1-base checkout --detach 1842e0b8ba8210474712ef7a00f8c50e0c84411a
git -C scratch/fm1-base submodule update --init --recursive
export AMBER_RADIO_BASE="$PWD/scratch/fm1-base"
python3 -B tools/beta.py pro
python3 -B tools/beta.py elite
python3 -B tools/beta.py fm1
```

Confira os hashes **antes** de atualizar o manifesto, caso esteja reproduzindo uma build. Os pacotes finais estão em web/downloads. Nunca envie flash.bin, ota.bin, o executável ELF ou arquivos de smk/factory ao teclado. Os binários da pasta factory contêm dados da coleção e referências de teste. O módulo usa fm1/firmware/src/f9_data.inc. Alterar presets exige atualizar ambos os formatos.

```sh
(cd web/downloads && shasum -a 256 -c SHA256SUMS)
python3 -B tests/collection.py
FROM_BETA=1 EXHAUSTIVE=1 sh tests/loaders.sh pro elite fm1
FROM_BETA=2 EXHAUSTIVE=1 sh tests/loaders.sh pro elite fm1
python3 -B tools/midi/reference.py
python3 -B tools/installer.py
node --check web/install/bundle.js
```

## Site e ensaio sem instrumento

O site é estático. O instalador baixa somente o pacote selecionado, verifica SHA-256, modelo e CRC antes da transferência e exige HTTPS ou localhost. Mantenha os três pacotes da Beta 1 e os seis da Beta 2 no servidor para retomar instalações anteriores. Edite web/install/{app,package,protocol}.js e gere novamente o bundle. A tabela MIDI vem das definições de ambas as plataformas. Mantenha as três páginas de entrada sincronizadas.

```sh
python3 -m http.server 8737 --bind 127.0.0.1 --directory web
```

Abra [o site local](http://127.0.0.1:8737/) em um navegador com Web MIDI. Para os testes de interface, use Node com Playwright e Chromium disponíveis. A variável CHROME é opcional e indica o caminho de um navegador local.

```sh
node tests/site.cjs
```

O ensaio tests/loaders.sh renderiza o progresso de 0 a 100%, verifica o título e o rodapé e compara o quadro de 65% desenhado pelos dois alvos. Os arquivos update-screen.ppm ficam em smk/scratch e fm1/scratch.

Os testes web abrem páginas locais, simulam as portas MIDI e silenciam o áudio. Ninguém precisa conectar um instrumento.

## GitHub Pages

O [site da Beta 3](https://4t59m4f784-creator.github.io/AMBER37/) usa a raiz da branch `gh-pages`. A árvore dessa branch deve coincidir com a pasta `web` da revisão aprovada. Mantenha o arquivo `.nojekyll`. As alterações em `main` não são publicadas automaticamente.

Para uma nova versão, confira `PUBLIC_BASE` e `SOURCE_URL` em `web/credits/generate.py`, gere as páginas com `python3 web/credits/generate.py` e confira os destinos e as licenças nos três idiomas. A branch `beta-3` identifica os fontes da distribuição R93 e F26. Compare os downloads servidos pelo site com `web/downloads/SHA256SUMS` e com o manifesto incorporado ao instalador.
