# Remanescência

> Quando a tecnologia envelhece, o que sobra? Obsoleto para quem?

Instalação interativa: cinco objetos eletrônicos aposentados que o público
aciona pelo próprio celular. Um ESP32-S3 cria uma rede Wi-Fi sem internet,
entrega IP por DHCP, sequestra o DNS e abre sozinho um portal com as placas
museológicas de cada objeto.

Firmware em **ESP-IDF puro** (sem Arduino), via PlatformIO.

## Os objetos

| Nº | Objeto | Acionamento |
|---|---|---|
| 01 | Ventoinha de fonte de PC | liga/desliga (desliga sozinha em 30 s) |
| 02 | Lâmpada | pisca irregularmente, como contato falhando |
| 03 | Máquina de fumaça | bombeia água tingida de vermelho com glitter |
| 04 | Leitor de CD | abre e fecha a gaveta |
| 05 | Caixa de som | toca uma música da memória do ESP32 |

## Como subir

```sh
# 1. firmware
pio run -t upload

# 2. site + música (o conteúdo estático vai para o LittleFS)
tools/make_placeholders.sh      # imagens provisórias, se ainda não há fotos
tools/make_audio.sh musica.mp3  # converte para IMA ADPCM 16 kHz mono
tools/build_data.sh             # web/ -> data/ (comprime html/css/js)
pio run -t uploadfs

# 3. acompanhar
pio device monitor
```

Depois é só conectar no Wi-Fi **`Remanescencia`** (rede aberta) com o celular:
o portal abre sozinho. Se não abrir, `http://192.168.4.1`.

## Estrutura

```
src/
  app_config.h        pinos, tempos, SSID, volume — tudo ajustável num lugar só
  objects/            relês e a máquina de estados dos 5 objetos
  net/                SoftAP + DHCP, sequestro de DNS, webserver
  fs/                 LittleFS e envio de arquivos estáticos
  audio/              I²S PDM-TX e decoder IMA ADPCM
web/                  fonte do site (é o que você edita)
data/                 gerado por tools/build_data.sh — não versionado
docs/PINOUT.md        pinagem, ligações e avisos de segurança
```

## Decisões que valem saber

**Áudio sai em um pino só.** O ESP32-S3 não tem DAC. A saída é I²S em modo
PDM-TX, que em modo master usa apenas o pino de dados (o driver ignora o clock
quando é `I2S_GPIO_UNUSED`). GPIO 15 → filtro RC → amplificador LM386. Sem
módulo externo. Detalhes em [docs/PINOUT.md](docs/PINOUT.md).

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
