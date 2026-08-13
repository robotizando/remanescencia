# Remanescência

> Quando a tecnologia envelhece, o que sobra? Obsoleto para quem?

Instalação interativa: cinco objetos eletrônicos aposentados que o público
aciona pelo próprio celular — mais um sexto, o ESP32-S3 que aciona os outros,
e um sétimo que não se aciona: a fonte que mantém todos os outros ligados.
Ele cria uma rede Wi-Fi sem internet, entrega IP por DHCP, sequestra o DNS e
abre sozinho um portal com as placas museológicas de cada objeto.

Firmware em **ESP-IDF puro** (sem Arduino), via PlatformIO.

## Os objetos

| Nº | Objeto | Acionamento |
|---|---|---|
| 01 | Ventoinha de fonte de PC | liga/desliga (desliga sozinha em 30 s) |
| 02 | Lâmpada | pisca irregularmente, como contato falhando |
| 03 | Disco rígido | liga/desliga (para sozinho em 30 s) |
| 04 | Leitor de CD | abre e fecha a gaveta |
| 05 | Caixa de som | toca uma música da memória do ESP32 |
| 06 | ESP32-S3 | pulsa o LED RGB da placa em vermelho, como um coração |
| 07 | Fonte de alimentação | nenhum — **sem hardware**, existe só como página |

O Nº07 não tem relê, GPIO nem entrada no firmware: a página dele é estática e
nunca chama `/api/trigger`. O botão só revela a resposta da fonte a quem tenta
desligá-la.

## Como subir

```sh
# 1. firmware
pio run -t upload

# 2. site + música (o conteúdo estático vai para o LittleFS)
tools/make_placeholders.sh      # imagens provisórias, se ainda não há fotos
tools/make_audio.sh musica.mp3  # -> web/audio/musica.wav
tools/build_data.sh             # web/ -> data/ (comprime html/css/js)
pio run -t uploadfs

# 3. acompanhar
pio device monitor
```

Depois é só conectar no Wi-Fi **`Remanescencia`** (rede aberta) com o celular:
o portal abre sozinho. Se não abrir, `http://192.168.4.1`.

O passo da música tem detalhe próprio logo abaixo, em [A música](#a-música).

## A música

O som não sai do celular: quem toca é o próprio ESP32-S3, lendo o arquivo do
LittleFS. O firmware toca **um único arquivo, de nome fixo**, e ele mora em
`web/audio/musica.wav`. Não existe um áudio por objeto — só o Nº05 tem som.

| Item | Valor |
|---|---|
| Formato | WAV **IMA ADPCM 4-bit** (`wFormatTag` 0x0011) |
| Canais | **mono** (1 canal) |
| Taxa de amostragem | **16 kHz** |
| Tamanho do bloco | qualquer um — o `make_audio.sh` gera 256 bytes, mas o firmware lê o valor do cabeçalho |
| Nome do arquivo | **`musica.wav`** — fixo, não é configurável pelo site |

Não adianta colocar um MP3: o firmware não tem decoder de MP3. O IMA ADPCM é um
decoder de tabela, roda sem PSRAM e sem nenhum componente externo. E não procure
opção de "bits" no seu editor: IMA ADPCM é **sempre** 4 bits por amostra, não
existe outra variante.

O `tools/build_data.sh` confere codec, canais e taxa do arquivo a cada build e
avisa se algo não bate — ele não reconverte, para não empilhar perda de geração
num arquivo que já está correto.

### Onde o arquivo fica

O mesmo arquivo aparece em três lugares ao longo do caminho:

```
web/audio/musica.wav     você põe aqui
data/audio/musica.wav    tools/build_data.sh copia para cá (pasta gerada)
/www/audio/musica.wav    caminho dentro do ESP32 — é o que o firmware abre
```

Você só mexe no primeiro; os outros dois são consequência. O `build_data.sh`
copia a pasta `audio/` inteira sem comprimir, porque ADPCM já é comprimido.

### Como converter

```sh
tools/make_audio.sh minha-musica.mp3   # -> web/audio/musica.wav
tools/build_data.sh                    # web/ -> data/
pio run -t uploadfs                    # grava o LittleFS
```

O `tools/make_audio.sh` aceita qualquer entrada que o **ffmpeg** (pré-requisito)
consiga ler — mp3, flac, m4a, wav — e sempre escreve em `web/audio/musica.wav`
com os parâmetros certos. Para converter na mão, é esta linha:

```sh
ffmpeg -i entrada.mp3 -ac 1 -ar 16000 -c:a adpcm_ima_wav -block_size 256 \
    web/audio/musica.wav
```

### Quando não sai som

Com `pio device monitor` aberto, acione o Nº05 e veja o log:

| No log aparece | O que houve | Correção |
|---|---|---|
| `nao achei /www/audio/musica.wav` | o arquivo não chegou ao LittleFS | `tools/make_audio.sh <arquivo>`, depois `tools/build_data.sh && pio run -t uploadfs` |
| `esperava IMA ADPCM mono` | formato ou número de canais errado | reconverter com `tools/make_audio.sh` — não copiar um `.wav` PCM na mão |
| `cabecalho WAV invalido` | arquivo truncado ou não é WAV | reconverter e regravar o filesystem |

Se **sai som mas todo distorcido**, e o mesmo arquivo toca bem no computador, o
problema não é o arquivo. Confira, nesta ordem:

1. **O filtro RC está montado?** Ele não é opcional — é o conversor D/A. No
   GPIO 15 só existe um bitstream de 1 bit a 2 MHz; pino direto no amplificador
   distorce sempre.
2. **`AUDIO_VOLUME_PERCENT`** ([app_config.h](src/app_config.h)) muito alto, ou
   o potenciômetro de entrada do amplificador aberto demais.
3. O *line mode* do PDM, se alguém mexeu em `audio_player_init()`.

Os três estão detalhados em [docs/PINOUT.md](docs/PINOUT.md#áudio--um-pino-só).

Atenção em clone novo: **`musica.wav` não vem no repositório**, e o
`tools/make_placeholders.sh` só gera imagens provisórias, nunca áudio. Sem rodar
o `make_audio.sh`, o botão do Nº05 acende "Tocando" na página e não sai som
nenhum.

## Estrutura

```
src/
  app_config.h        pinos, tempos, SSID, volume — tudo ajustável num lugar só
  objects/            relês, LED RGB e a máquina de estados dos 6 objetos
  net/                SoftAP + DHCP, sequestro de DNS, webserver
  fs/                 LittleFS e envio de arquivos estáticos
  audio/              I²S PDM-TX e decoder IMA ADPCM
web/                  fonte do site (é o que você edita)
  audio/musica.wav    a música do OBJETO Nº05 — criada por tools/make_audio.sh
tools/                conversão do áudio, imagens provisórias e build do data/
data/                 gerado por tools/build_data.sh — não versionado
docs/PINOUT.md        pinagem, ligações e avisos de segurança
```

## Decisões que valem saber

**Áudio sai em um pino só.** O ESP32-S3 não tem DAC. A saída é I²S em modo
PDM-TX, configurado em *DAC line mode* — um slot só na linha, sem clock nenhum
para emitir. GPIO 15 → filtro RC → amplificador LM386. Sem módulo externo.
Detalhes em [docs/PINOUT.md](docs/PINOUT.md).

**IMA ADPCM 4-bit, 16 kHz mono.** ~8 KB/s: um minuto de música ocupa ~480 KB
dos ~13 MB de LittleFS. Decoder de tabela, custo de CPU quase zero, sem
componente externo.

**O site funciona sem JavaScript.** A janelinha de captive portal do iOS é um
navegador limitado, então o botão ACIONAR é um `<form>` de verdade: o firmware
responde 303 e devolve o visitante para a página. Com JS, o mesmo botão vira
`fetch` e passa a refletir o estado real do hardware por polling.

**Detecção de portal responde 302, não 204.** Devolver 204 em `/generate_204`
faria o Android achar que existe internet e nenhum portal apareceria. Já as
sondas do iOS recebem o `index.html` direto, que é o que faz o site aparecer
de cara na janelinha.

**A temporização não mora no webserver.** Os handlers HTTP só enfileiram
comandos; o pisca da lâmpada, o pulso do CD e o auto-desligamento rodam numa
task própria com tick de 50 ms. O servidor nunca fica bloqueado esperando
hardware.

## Ajustes rápidos

Quase tudo que se mexe na bancada está em [src/app_config.h](src/app_config.h):
tempo de auto-desligamento por objeto, faixa do pisca da lâmpada, duração do
pulso do CD, volume, SSID e a polaridade dos relês (`RELAY_ACTIVE_LEVEL`).
