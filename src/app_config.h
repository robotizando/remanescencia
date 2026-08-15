/*
 * Remanescencia - configuracao central do projeto.
 *
 * Tudo que e' ajustavel na bancada (pinos, tempos, SSID, volume) mora aqui,
 * para nao precisar cacar constante espalhada pelo codigo.
 */
#pragma once

#include "driver/gpio.h"

/* ------------------------------------------------------------------ */
/* Pinagem - ESP32-S3-DevKitC-1 N16R8                                  */
/*                                                                     */
/* Proibidos nesta placa: 26-32 (flash SPI), 33-37 (PSRAM octal),      */
/* 19/20 (USB nativo), 43/44 (console UART0), 0/3/45/46 (strapping).   */
/* ------------------------------------------------------------------ */
#define PIN_RELAY_FAN       GPIO_NUM_4    /* OBJETO 01 - ventoinha 12V           */
#define PIN_RELAY_LAMP      GPIO_NUM_5    /* OBJETO 02 - lampada 220V            */
#define PIN_RELAY_HDD       GPIO_NUM_6    /* OBJETO 03 - motor do disco rigido   */
#define PIN_RELAY_CD        GPIO_NUM_7    /* OBJETO 04 - contatos do eject do CD */

/* OBJETO 05 - unico pino de audio. PDM-TX em modo master nao usa pino de
 * clock (o driver ignora clk == I2S_GPIO_UNUSED), entao daqui sai direto
 * para o filtro RC e do filtro para o amplificador LM386. */
#define PIN_AUDIO_PDM_DOUT  GPIO_NUM_15

/* OBJETO 06 - LED RGB (WS2812) ja' soldado na propria DevKitC-1, sem fio
 * nenhum. Na revisao v1.0 da placa ele esta' no GPIO 48; na v1.1 mudou para
 * o 38. Se o LED nao acender, troque aqui e recompile. */
#define PIN_RGB_LED         GPIO_NUM_48

/* Nivel logico que ENERGIZA o rele. Aqui e' um modulo individual por canal,
 * ativo-alto; os modulos optoacoplados de 4 canais costumam ser ativo-baixo,
 * nesse caso troque para 0. */
#define RELAY_ACTIVE_LEVEL  1

/* ------------------------------------------------------------------ */
/* Comportamento dos objetos                                           */
/* ------------------------------------------------------------------ */
#define OBJECTS_TICK_MS         50      /* passo da maquina de estados        */
#define OBJECT_RATE_LIMIT_MS    500     /* ignora acionamentos repetidos      */

/* Auto-desligamento: protege o hardware quando ninguem desliga.
 * 0 = fica ligado indefinidamente.
 *
 * Na ventoinha e no HD isto e' corte de seguranca. Na lampada e' a duracao
 * do efeito: a rajada de pisca dura esse tempo e termina sozinha, como as
 * batidas do coracao (OBJETO 06). Nao aumente achando que 5 s e' pouco
 * para o rele - o rele nao precisa de protecao aqui, quem manda no numero
 * e' o tempo que a falha deve durar diante de quem esta olhando. */
#define AUTO_OFF_FAN_MS         (30 * 1000)        /* 30 segundos */
#define AUTO_OFF_LAMP_MS        (5 * 1000)         /* 5 segundos  */
#define AUTO_OFF_HDD_MS         (30 * 1000)        /* 30 segundos */

/* Lampada: pisca em intervalos aleatorios, simulando falha eletrica. */
#define LAMP_FLICKER_MIN_MS     200
#define LAMP_FLICKER_MAX_MS     1000

/* Leitor de CD: pulso nos contatos do botao de eject + tempo para a
 * gaveta terminar o curso antes de aceitar outro toque. */
#define CD_PULSE_MS             300
#define CD_COOLDOWN_MS          3000

/* ESP32-S3: cada acionamento dispara uma rajada curta de batidas no LED
 * vermelho e termina sozinha. HEART_PERIOD_MS e' a "frequencia cardiaca":
 * o desenho da batida acompanha, porque e' descrito em fracao do ciclo. */
#define HEART_BEATS             5       /* batidas por acionamento    */
#define HEART_PERIOD_MS         1000    /* duracao de uma batida      */
#define HEART_FRAME_MS          20      /* passo da animacao (50 fps) */
#define HEART_MAX_BRIGHT        180     /* 0-255; em 255 machuca de perto */

/* ------------------------------------------------------------------ */
/* Audio                                                               */
/* ------------------------------------------------------------------ */
#define AUDIO_SAMPLE_RATE_HZ    16000
#define AUDIO_FILE_PATH         STORAGE_MOUNT_POINT "/audio/musica.wav"
#define AUDIO_VOLUME_PERCENT    80      /* 0-100, atenuacao digital  */
#define AUDIO_FADE_MS           20      /* evita estalo no alto-falante */

/* ------------------------------------------------------------------ */
/* Rede                                                                */
/* ------------------------------------------------------------------ */
#define AP_SSID                 "Remanescencia"
/* WPA2 aceita de 8 a 63 caracteres. Sem senha o celular avisa "rede nao
 * segura" bem na hora em que a pessoa esta' diante da obra; quem visita nao
 * digita nada, entra pelo QR code da plaquinha (tools/make_wifi_qr.sh). */
#define AP_PASSWORD             "12345678"
#define AP_CHANNEL              1
#define AP_MAX_CONNECTIONS      8
#define AP_IP_ADDR              "192.168.4.1"
#define AP_NETMASK              "255.255.255.0"
#define PORTAL_URL              "http://" AP_IP_ADDR "/"

/* ------------------------------------------------------------------ */
/* Sistema de arquivos                                                 */
/* ------------------------------------------------------------------ */
#define STORAGE_PARTITION_LABEL "storage"
#define STORAGE_MOUNT_POINT     "/www"
