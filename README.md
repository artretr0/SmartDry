# SmartDry — Sistema IoT de Monitoramento e Controle de Secador Industrial

Projeto desenvolvido para a disciplina de **Sistemas Embarcados e Prototipação**, da Escola Politécnica de Pernambuco (POLI/UPE).

## 1. Sobre o projeto

O **SmartDry** é um protótipo de sistema IoT que simula o monitoramento e o controle de um secador industrial utilizando um microcontrolador ESP32.

O sistema permite monitorar variáveis de processo, controlar atuadores remotamente, identificar condições anormais e armazenar dados históricos para análise.

O projeto integra comunicação Bluetooth, Wi-Fi, MQTT, ThingsBoard, Node-RED e SQLite, demonstrando conceitos de automação industrial e sistemas embarcados.

## 2. Hardware utilizado

| Componente | GPIO | Função |
|---|---|---|
| Potenciômetro 10 kΩ | 34 | Simulação da temperatura |
| Potenciômetro 10 kΩ | 35 | Simulação da umidade |
| LDR + resistor 10 kΩ | 32 | Simulação da obstrução de produto |
| Botão push-button | 4 | Entrada digital de comando local |
| LED de aquecimento | 18 | Acionamento digital |
| LED de ventilação | 22 | Controle proporcional por PWM |
| LED de alarme | 19 | Sinalização de condições anormais |

Os componentes estão conectados ao ESP32 por meio de uma protoboard, jumpers e resistores de proteção de 330 Ω para os LEDs.

As grandezas industriais são simuladas para fins didáticos. Os LEDs representam os atuadores, sem acionar cargas industriais reais.

## 3. Tecnologias utilizadas

- **ESP32:** aquisição de sinais e controle dos atuadores.
- **Arduino IDE:** desenvolvimento do firmware em C++.
- **Bluetooth Classic (SPP):** comunicação bidirecional com celular Android.
- **Wi-Fi e MQTT:** transmissão de telemetria e recebimento de comandos.
- **ThingsBoard CE:** supervisão, histórico, alarmes e controle remoto.
- **Node-RED:** processamento e encaminhamento das mensagens MQTT.
- **Aedes:** broker MQTT utilizado na integração com o banco.
- **SQLite:** armazenamento das leituras e execução de consultas SQL.
- **Docker:** execução do ThingsBoard e PostgreSQL.

## 4. Arquitetura do sistema

```text
                     CELULAR ANDROID
                            |
                     Bluetooth SPP
                            |
                         ESP32
                   /                 \
                  /                   \
        MQTT - Porta 1883       MQTT - Porta 1884
                |                       |
           ThingsBoard                Aedes
                |                       |
     Dashboard / Alarmes             Node-RED
     Controle RPC                       |
                                       SQLite
                                     smartdry.db
```

O ESP32 publica os dados simultaneamente nos dois brokers MQTT.

O ThingsBoard recebe as telemetrias e permite enviar comandos RPC. O Node-RED recebe uma cópia das medições por meio do Aedes e realiza a gravação no SQLite.

## 5. Funcionalidades

### Monitoramento

O sistema acompanha:

- Temperatura simulada do secador (0–150 °C).
- Umidade simulada do produto (0–100%).
- Obstrução simulada por sensor LDR (0–100%).
- Estado do botão operacional.
- Estado do aquecimento.
- Intensidade da ventilação (PWM).
- Estado do alarme local.

As leituras são realizadas utilizando `analogReadMilliVolts()`, com média de dez amostras por entrada analógica.

### Controle por Bluetooth

O ESP32 utiliza a biblioteca `BluetoothSerial.h` para comunicação com um celular Android.

Comandos disponíveis:

| Comando | Função |
|---|---|
| `LIGAR_AQUECIMENTO` | Liga o LED de aquecimento |
| `DESLIGAR_AQUECIMENTO` | Desliga o LED de aquecimento |
| `SET_FAN:50` | Ajusta a ventilação para 50% |
| `SET_FAN:100` | Ajusta a ventilação para 100% |
| `SET_FAN:0` | Desliga a ventilação |
| `GET_STATUS` | Consulta os estados dos atuadores |
| `GET_SENSORES` | Consulta as leituras dos sensores |

Comandos inválidos e valores fora da faixa permitida geram respostas de erro.

### Controle pelo ThingsBoard

O dashboard permite:

- Visualizar temperatura, umidade e obstrução.
- Acompanhar gráficos históricos.
- Ligar e desligar o aquecimento.
- Ajustar a ventilação por PWM.
- Visualizar os estados reais dos atuadores.
- Consultar alarmes.

Os principais métodos RPC implementados são:

| Método | Função |
|---|---|
| `setRele` | Liga/desliga o aquecimento |
| `setPwm` | Define a ventilação entre 0% e 100% |
| `getEstado` | Retorna os estados dos atuadores |

### Alarmes

O sistema possui monitoramento de temperatura elevada no ThingsBoard:

- **Disparo:** temperatura acima de 120 °C.
- **Limpeza:** temperatura igual ou inferior a 115 °C.

Também existe uma sinalização local por LED para condições anormais simuladas no processo.

## 6. Estrutura do repositório

```text
SmartDry/
├── firmware/
│   └── SmartDry.ino
├── node-red/
│   └── smartdry_flow.json
├── sql/
│   └── consultas.sql
├── dashboard/
│   └── thingsboard_dashboard.json
├── docker/
│   └── docker-compose.yml
└── README.md
```

## 7. Como executar o projeto

### 7.1. Iniciar o ThingsBoard

Instale o Docker Desktop e utilize o arquivo `docker-compose.yml` disponibilizado na pasta `docker`.

Configure as variáveis de ambiente necessárias e execute, no diretório do arquivo:

```powershell
docker compose up -d
```

Acesse o ThingsBoard:

`http://localhost:8080`

A porta MQTT utilizada é `1883`.

O dispositivo SmartDry deve ser cadastrado no ThingsBoard, com suas credenciais próprias.

### 7.2. Configurar o ESP32

Abra o arquivo `SmartDry_2_0.ino` no Arduino IDE.

Instale as bibliotecas necessárias:

- PubSubClient
- ArduinoJson
- BluetoothSerial (incluída no suporte ao ESP32)

Configure localmente as credenciais de Wi-Fi, o endereço IP do servidor e o Access Token do ThingsBoard.

Selecione a placa ESP32 correspondente. Caso necessário, configure o esquema de partição **Huge APP**, devido à utilização simultânea de Wi-Fi e Bluetooth.

Carregue o firmware e abra o Monitor Serial em `115200 baud`.

**Atenção:** não publique senhas ou tokens reais no repositório.

### 7.3. Iniciar o Node-RED

Com Node.js e Node-RED instalados, execute:

```powershell
node-red
```

Acesse:

`http://localhost:1880`

Importe o arquivo `node-red/smartdry_flow.json`.

Configure o broker Aedes na porta `1884` e ajuste os nós MQTT para o tópico:

`smartdry/telemetria`

### 7.4. Configurar o SQLite

Crie o banco `smartdry.db` e utilize o script disponibilizado em:

`sql/consultas.sql`

Configure os nós SQLite do Node-RED para apontarem para o arquivo criado.

O banco registra temperatura, umidade, obstrução e estados dos atuadores, permitindo análises históricas.

### 7.5. Importar o dashboard

No ThingsBoard, importe:

`dashboard/thingsboard_dashboard.json`

Associe os widgets ao dispositivo SmartDry cadastrado na plataforma.

## 8. Consultas SQL

O projeto disponibiliza três consultas principais:

1. **Últimas leituras:** apresenta os registros recentes do secador.
2. **Resumo operacional:** calcula médias e valores máximos das grandezas monitoradas.
3. **Condições críticas:** identifica registros de temperatura elevada, obstrução excessiva e alarmes.

Os comandos estão disponíveis em `sql/consultas.sql`.

## 9. Testes realizados

Foram realizados testes de:

- Leitura dos sensores analógicos.
- Comunicação Bluetooth bidirecional.
- Acionamento dos LEDs pelo celular.
- Controle remoto via ThingsBoard.
- Sincronização dos estados dos atuadores.
- Disparo e limpeza de alarmes.
- Reconexão automática MQTT.
- Transmissão simultânea para ThingsBoard e Aedes.
- Gravação e consulta de registros no SQLite.

## 10. Demonstração e documentação

**Vídeo demonstrativo:** [Inserir link do vídeo]

**Relatório técnico:** [Inserir link do relatório em PDF]

**Apresentação:** [Inserir link, se desejado]

## 11. Considerações finais

O SmartDry demonstra a integração entre sistemas embarcados, comunicação sem fio, supervisão industrial e persistência de dados.

O protótipo permite simular condições operacionais de um secador, realizar comandos locais e remotos, acompanhar alarmes e consultar o histórico das variáveis monitoradas.

A solução foi desenvolvida com componentes de baixo custo e ferramentas amplamente utilizadas em aplicações de IoT e automação.

---

**Instituição:** Universidade de Pernambuco — Escola Politécnica de Pernambuco (POLI/UPE)

**Disciplina:** Sistemas Embarcados e Prototipação

**Professor:** Emmanuel Andrade

**Integrantes:** Arthur Caldas Trigueiro e Rodrigo Vilarim
