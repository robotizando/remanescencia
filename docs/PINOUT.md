# Pinagem e ligações — Remanescência

Placa: **ESP32-S3-DevKitC-1 N16R8** (16 MB flash, 8 MB PSRAM octal).

Todos os pinos ficam definidos em um lugar só: [src/app_config.h](../src/app_config.h).

## Tabela

| Função | GPIO | Objeto | Comportamento |
|---|---|---|---|
| Relê 1 | **4** | Nº01 Ventoinha (12 V) | liga/desliga, auto-off em 30 s |
| Relê 2 | **5** | Nº02 Lâmpada (220 V) | pisca em intervalos aleatórios de 400 ms a 2 s |
| Relê 3 | **6** | Nº03 Máquina de fumaça (bomba 12 V) | liga/desliga, auto-off em 10 min |
| Relê 4 | **7** | Nº04 Leitor de CD | pulso de 300 ms nos contatos do eject |
| Áudio PDM | **15** | Nº05 Caixa de som | **único pino de áudio** |

## GPIOs que não podem ser usados nesta placa

| Faixa | Motivo |
|---|---|
| 26–32 | SPI da flash |
| **33–37** | **PSRAM octal (a variante R8 usa)** |
| 19, 20 | USB nativo |
| 43, 44 | console UART0 |
| 0, 3, 45, 46 | strapping de boot |

## Relês

Módulo de 4 canais optoacoplado, **ativo-baixo** (o mais comum). Se o seu for
ativo-alto, troque `RELAY_ACTIVE_LEVEL` para `1` em `app_config.h` — é a única
mudança necessária.

```
ESP32-S3 GPIO 4/5/6/7 ──────> IN1..IN4 do módulo
              3V3 ──[10k]──── cada IN   (pull-up anti-clique no boot)
              GND ──────────── GND      (comum obrigatório)
     fonte 5V externa ───────> VCC das bobinas
```

O pull-up de 10 k importa: no reset o GPIO fica em alta impedância, e sem ele
o relê pode fechar por um instante antes do firmware assumir o pino. O
`relay_init()` também escreve o nível inativo **antes** de configurar o pino
como saída, pelo mesmo motivo.

> ⚠️ **220 V.** O bocal e o bulbo do OBJETO Nº02 são quebrados de propósito.
> Um bocal 220 V quebrado ao alcance do público é risco real de choque.
> Mantenha atrás de vidro ou fora de alcance, e o circuito atrás de um DR.
> Alternativa mais segura: simular com lâmpada LED de 12 V.

## Áudio — um pino só

O ESP32-S3 **não tem DAC** (o ESP32 clássico tinha nos GPIO 25/26). A saída é
I²S em modo **PDM-TX**, que em modo master usa apenas o pino de dados: o driver
ignora o pino de clock quando ele é `I2S_GPIO_UNUSED`. Não há módulo DAC,
I²C ou I²S no meio — é o GPIO 15 direto no filtro.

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

Ajuste fino de volume também dá para fazer por software, em
`AUDIO_VOLUME_PERCENT` (`app_config.h`).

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
