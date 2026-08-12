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
#define PIN_RELAY_SMOKE     GPIO_NUM_6    /* OBJETO 03 - bomba da maquina fumaca */
#define PIN_RELAY_CD        GPIO_NUM_7    /* OBJETO 04 - contatos do eject do CD */

/* OBJETO 05 - unico pino de audio. PDM-TX em modo master nao usa pino de
 * clock (o driver ignora clk == I2S_GPIO_UNUSED), entao daqui sai direto
 * para o filtro RC e do filtro para o amplificador LM386. */
#define PIN_AUDIO_PDM_DOUT  GPIO_NUM_15

/* Nivel logico que ENERGIZA o rele. A maioria dos modulos optoacoplados de
 * 4 canais e' ativo-baixo; se o seu for ativo-alto, troque para 1. */
#define RELAY_ACTIVE_LEVEL  0

/* ------------------------------------------------------------------ */
/* Comportamento dos objetos                                           */
/* ------------------------------------------------------------------ */
#define OBJECTS_TICK_MS         50      /* passo da maquina de estados        */
#define OBJECT_RATE_LIMIT_MS    500     /* ignora acionamentos repetidos      */

/* Auto-desligamento: protege o hardware quando ninguem desliga.
 * 0 = fica ligado indefinidamente. */
#define AUTO_OFF_FAN_MS         (30 * 1000)        /* 30 segundos */
#define AUTO_OFF_LAMP_MS        (10 * 60 * 1000)   /* 10 minutos  */
#define AUTO_OFF_SMOKE_MS       (10 * 60 * 1000)   /* 10 minutos  */

/* Lampada: pisca em intervalos aleatorios, simulando falha eletrica. */
#define LAMP_FLICKER_MIN_MS     400
#define LAMP_FLICKER_MAX_MS     2000

/* Leitor de CD: pulso nos contatos do botao de eject + tempo para a
 * gaveta terminar o curso antes de aceitar outro toque. */
#define CD_PULSE_MS             300
#define CD_COOLDOWN_MS          3000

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
