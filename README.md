# Monitoramento de Sinais Vitais com IoT e Alertas Automáticos

Projeto acadêmico da disciplina **Objetos Inteligentes Conectados**, da Universidade Presbiteriana Mackenzie (A4). Proposta de protótipo educacional para demonstrar aquisição de sinais vitais **simulados**, processamento na ESP32, alerta por LED e comunicação **MQTT sobre TCP/IP** com o broker público HiveMQ.

> **Nota de integridade:** o projeto foi preparado para teste **virtual** no Wokwi. Ele NÃO mede sinais vitais reais, NÃO é dispositivo médico, e dados de simulação NÃO devem ser apresentados como resultados fisiológicos reais. Não foi feita validação física. Preencha os resultados experimentais somente depois de executar a simulação.

## Hardware virtual

- ESP32 DevKit (emulador Wokwi; Wi-Fi Wokwi-GUEST)
- MAX30102 custom chip virtual, interface I²C, endereço `0x57`. O modelo-base expõe *BPM* e *SpO₂ sintéticos* nos registradores **0x00** e **0x01**. **Esse formato é específico da implementação virtual, não corresponde ao mapa real de registradores do MAX30102.**
- LED vermelho (ânodo via resistor de **220 Ω** ao GPIO 4; cátodo GND)
- Alimentação virtual da ESP32, SDA GPIO 21, SCL GPIO 22

## Fonte e autoria do chip virtual

Partir do projeto público de exemplo em https://wokwi.com/projects/475585222608740353, que já contém os arquivos `max30102.chip.c` e `max30102.chip.json`. Os direitos e a autoria do chip virtual pertencem aos criadores do exemplo; este repositório contém o firmware específico desta atividade, e o link do projeto-base é mantido para atribuição. Caso redistribua os arquivos do chip, confira a licença e obtenha permissão quando necessário.

## Broker MQTT

- Nome: **HiveMQ Public Broker**
- Host: `broker.hivemq.com` (não colocar `mqtt://` no ESP32)
- ESP32: porta TCP **1883** (não criptografada, apenas dados sintéticos)
- Painel Web: `wss://broker.hivemq.com:8884/mqtt`
- Tópico-base: `mackenzie/ods3/hs2026a4`

| Tópico | Fluxo | Conteúdo |
|---|---|---|
| `/sinais` | ESP32 → painel | `seq`, `bpm`, `spo2`, `valido`, `led`, `simulacao`, `t_esp_ms` |
| `/sinais/ack` | painel → ESP32 | número da sequência recebida |
| `/latencia/sensor_rtt` | ESP32 → painel | medição do tempo ida+volta da amostra até ACK |
| `/alerta/comando` | painel → ESP32 | `ON|identificador`, `OFF|identificador`, `AUTO|identificador` |
| `/alerta/ack` | ESP32 → painel | confirmação do acionamento, ID, modo e LED |
| `/alerta/estado` | ESP32 → painel | estado atual do LED |

Os sufixos listados devem ser acrescentados ao tópico-base. Broker público compartilhado: **não publique dados pessoais ou reais**.

## Como executar

1. Entre no projeto-base do MAX30102 virtual: https://wokwi.com/projects/475585222608740353
2. Salve uma cópia na sua conta Wokwi.
3. Remova do diagrama o sensor DS18B20 ligado ao GPIO 4 (e seu fio) para liberar o pino. A tela OLED pode ser removida se não será usada. **Preserve a ligação original do MAX30102 nos pinos SDA=21/SCL=22.**
4. Adicione um `wokwi-led` e um `wokwi-resistor`; faça GPIO4 → resistor 220 Ω → ânodo LED, cátodo LED → GND.
5. Copie o código de `sketch.ino` para a aba correspondente no Wokwi.
6. Na aba `libraries.txt`, escreva `PubSubClient`.
7. Clique em **Start the simulation** e aguarde as mensagens `MQTT CONECTADO!` e `PUBLICADO...` no monitor serial.
8. Abra `painel_mqtt.html` no navegador com internet e clique em **Conectar ao broker**. Confirme que o tópico-base é idêntico no código e no painel.
9. Veja as amostras virtuais, clique em **LIGAR**, **DESLIGAR**, **AUTOMÁTICO**. O LED deve reagir no Wokwi.
10. Registre quatro medições de cada tipo, salve os gráficos e o CSV, obtenha capturas de tela e documente os resultados observados.

## Verificações

- Acesso I²C ao chip virtual na ESP32
- Wi-Fi conectado à `Wokwi-GUEST`
- Pub/Sub pelo HiveMQ (mensagens no browser)
- LED aciona por limiar ilustrativo ou comando MQTT remoto
- Registro de 4 ciclos de comando→ACK e 4 de sensor→painel→ACK
- Retomada da comunicação após interrupção simulada da conexão

## Tempo de resposta: LIMITAÇÕES

O **tempo comando→ACK** é medido no painel pelo mesmo relógio `performance.now()`, do envio do comando até o recebimento da confirmação de que o LED foi atualizado na ESP32. Ele inclui comunicação MQTT e tempo de processamento de ida e volta, portanto **não equivale ao tempo físico exato até o LED**.

O **tempo sensor→painel→ACK** é medido pela ESP32 com `millis()` desde o início da leitura I²C até o recebimento de um ACK enviado pelo painel após receber a mensagem. É uma medida *round-trip* (ida e volta), usada como indicador conservador; **não é o tempo unidirecional exato exigido no enunciado**. Não converta automaticamente em metade sem justificar e validar a hipótese de simetria. Essa limitação deve ser exposta na seção Resultados.

## Documentação e entrega

- Adicione fotos/capturas da simulação funcionando, do painel MQTT e dos dois gráficos.
- Insira no artigo o URL do projeto Wokwi salvo na SUA conta, o link deste repositório e o link de um vídeo de demonstração no YouTube como **não listado**.
- No vídeo, explique ESP32, sensor virtual, LED, código, conexão TCP/IP MQTT e envie comandos na prática, mantendo rosto visível e falando.
- Registre resultados reais da execução virtual, não invente valores.

## Fontes técnicas

- MAX30102 datasheet: https://www.analog.com/media/en/technical-documentation/data-sheets/MAX30102.pdf
- ESP32: https://documentation.espressif.com/esp32-wroom-32_datasheet_en.html
- MQTT: https://mqtt.org/
- HiveMQ público: https://www.hivemq.com/mqtt/public-mqtt-broker/
- Wokwi custom chips: https://docs.wokwi.com/chips-api/getting-started
- MQTT.js (dashboard): https://github.com/mqttjs/MQTT.js
