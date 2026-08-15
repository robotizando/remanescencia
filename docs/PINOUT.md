# Pinagem e ligações — Remanescência

Placa: **ESP32-S3-DevKitC-1 N16R8** (16 MB flash, 8 MB PSRAM octal).

Todos os pinos ficam definidos em um lugar só: [src/app_config.h](../src/app_config.h).

## Tabela

| Função | GPIO | Objeto | Comportamento |
|---|---|---|---|
| Relê 1 | **4** | Nº01 Ventoinha (12 V) | liga/desliga, auto-off em 30 s |
| Relê 2 | **5** | Nº02 Lâmpada (220 V) | pisca em intervalos aleatórios de 200 ms a 1 s, apaga sozinha em 5 s |
| Relê 3 | **6** | Nº03 Disco rígido (motor 12 V) | liga/desliga, auto-off em 30 s |
| Relê 4 | **7** | Nº04 Leitor de CD | pulso de 300 ms nos contatos do eject |
| Áudio PDM | **15** | Nº05 Caixa de som | **único pino de áudio** |
| LED RGB | **48** | Nº06 ESP32-S3 | 5 batidas em vermelho, apaga sozinho |
| — | — | Nº07 Fonte de alimentação | **sem hardware** — existe só como página |

## GPIOs que não podem ser usados nesta placa

| Faixa | Motivo |
|---|---|
| 26–32 | SPI da flash |
| **33–37** | **PSRAM octal (a variante R8 usa)** |
| 19, 20 | USB nativo |
| 43, 44 | console UART0 |
| 0, 3, 45, 46 | strapping de boot |

## Relês

Um módulo de relê individual por canal, **ativo-alto**. Se o seu for ativo-baixo
(caso comum nos módulos optoacoplados de 4 canais), troque `RELAY_ACTIVE_LEVEL`
para `0` em `app_config.h` — é a única mudança necessária.

```
ESP32-S3 GPIO 4/5/6/7 ──────> IN de cada módulo
              GND ──[10k]──── cada IN   (pull-down anti-clique no boot)
              GND ──────────── GND      (comum obrigatório)
     fonte 5V externa ───────> VCC das bobinas
```

O resistor acompanha a polaridade: em ativo-alto ele puxa a entrada para GND
(nível inativo 0 V); em módulo ativo-baixo seria um pull-up de 10k para 3V3.

Esse resistor de 10 k importa: no reset o GPIO fica em alta impedância, e sem ele
o relê pode fechar por um instante antes do firmware assumir o pino. O
`relay_init()` também escreve o nível inativo **antes** de configurar o pino
como saída, pelo mesmo motivo.

> ⚠️ **220 V.** O bocal e o bulbo do OBJETO Nº02 são quebrados de propósito.
> Um bocal 220 V quebrado ao alcance do público é risco real de choque.
> Mantenha atrás de vidro ou fora de alcance, e o circuito atrás de um DR.
> Alternativa mais segura: simular com lâmpada LED de 12 V.

## LED RGB — o coração, sem fio nenhum

O OBJETO Nº06 é a própria placa, e ele não precisa de montagem: usa o WS2812
que já vem soldado na DevKitC-1. Nada para ligar, nada para alimentar.

O detalhe é a revisão da placa: na **v1.0** esse LED está no **GPIO 48**, e na
**v1.1** passou para o **GPIO 38**. O padrão aqui é o 48. Se ao acionar o Nº06 o
LED não acender (e o log não reclamar de nada), troque `PIN_RGB_LED` para
`GPIO_NUM_38` em [app_config.h](../src/app_config.h) e recompile — é a única
mudança necessária.

O brilho é limitado por `HEART_MAX_BRIGHT` (180 de 255): em 255 o LED incomoda
de perto, e a placa fica ao alcance do público. O ritmo sai de `HEART_PERIOD_MS`
e a quantidade de batidas de `HEART_BEATS`.

## Áudio — um pino só

O ESP32-S3 **não tem DAC** (o ESP32 clássico tinha nos GPIO 25/26). A saída é
I²S em modo **PDM-TX**, configurado em **DAC line mode**
(`I2S_PDM_TX_ONE_LINE_DAC`): um slot só na linha e nenhum clock para emitir, o
áudio sai pelo pino de dados sozinho. Não há módulo DAC, I²C ou I²S no meio —
é o GPIO 15 direto no filtro.

> ⚠️ **Slot e clock vêm de macros diferentes** — não troque as duas juntas.
>
> O *slot* precisa ser `I2S_PDM_TX_SLOT_DAC_DEFAULT_CONFIG`. A macro sem `DAC`
> usa `I2S_PDM_TX_ONE_LINE_CODEC`, que intercala os slots esquerdo e direito no
> mesmo fio esperando um receptor PDM com clock para separá-los; um filtro RC
> não separa nada, integra a mistura, e o som sai distorcido.
>
> O *clock*, ao contrário, fica na macro **normal**
> `I2S_PDM_TX_CLK_DEFAULT_CONFIG`. A variante `_CLK_DAC_` usa `fs = taxa/100`,
> que dá `fp/fs = 6` — fora do que o próprio driver espera ("mostly should be 1
> or 2") — e a música toca lenta. Com `fs = 480` a velocidade fica certa.

```
GPIO15 ──[1k]──┬──[1k]──┬──||──[pot 10k]──> IN+ do amplificador LM386
               │        │  1µF                       │
             10nF     10nF                        GND comum
               │        │
              GND      GND
```

Dois estágios RC de 1 kΩ + 10 nF (fc ≈ 16 kHz) transformam o bitstream PDM em
sinal analógico. O capacitor de 1 µF tira o nível DC e o potenciômetro ajusta
o volume de entrada. O amplificador vai em 5 V, com GND comum ao ESP32.

> ⚠️ **O filtro não é opcional: ele *é* o conversor D/A.** No GPIO 15 não existe
> áudio, e sim um bitstream de 1 bit chaveando 0/3,3 V a 2,048 MHz. Ligar o pino
> direto no LM386 dá som distorcido, por três motivos somados: a portadora de
> 2 MHz chega inteira ao amplificador, o nível DC de ~1,65 V do PDM entra na
> entrada dele, e 3,3 Vpp numa entrada que espera dezenas de mV (ganho 20)
> ceifa. Cada polo RC atenua a portadora em ~42 dB, e o áudio de 16 kHz só vai
> até 8 kHz, bem abaixo do corte.

Muitos módulos LM386 prontos já vêm com potenciômetro e capacitor de entrada.
Nesse caso monte só a passa-baixa (os dois resistores e os dois capacitores) e
entre no pino de sinal do módulo.

Se depois do filtro ainda distorcer nos picos, baixe `AUDIO_VOLUME_PERCENT` em
[app_config.h](../src/app_config.h) antes de mexer no circuito.

Ajuste fino de volume também dá para fazer por software, em
`AUDIO_VOLUME_PERCENT` (`app_config.h`).

O formato do arquivo de música, o nome dele e onde colocá-lo estão em
[README.md](../README.md#a-música).

## Alimentação

- ESP32-S3: 5 V pela USB ou pelo pino 5V
- Bobinas dos relês: **fonte 5 V separada**, não o regulador da DevKit
- Amplificador: 5 V
- **GND comum entre tudo** — sem isso os relês disparam sozinhos

## Verificando antes de ligar os objetos

1. `pio device monitor` e confira o log de boot: `4 reles inicializados`
2. Com um multímetro em continuidade, acione cada objeto pelo site e
   confirme o relê certo fechando — **antes** de ligar 220 V em qualquer coisa
3. Áudio: confirme sinal no GPIO 15 sozinho, sem nenhum outro pino ligado
