# Projeto de Controle de Aerogerador

## Descrição
Este projeto desenvolvido para a disciplina SEL0373 - Projetos em IOT - consiste no desenvolvimento de um sistema embarcado para monitoramento e controle de um aerogerador, com ênfase na aquisição de dados angulares, atuação sobre os subsistemas mecânicos e transmissão de telemetria em tempo real. O firmware é implementado em C para a plataforma ESP32, utilizando ESP-IDF por meio do ambiente PlatformIO. Ele integra a aquisição sensorial, o controle de atuadores, a comunicação sem fio e a supervisão remota por meio de protocolos de rede.

## Objetivos
- Implementar um sistema de medição e controle das posições da torre e da pá do aerogerador.
- Estabelecer uma interface de comunicação entre o módulo embarcado e uma camada de supervisão remota.
- Disponibilizar telemetria em tempo real para análise, monitoramento e posterior validação experimental.
- Permitir operação em modos automáticos e manuais, conforme a necessidade de teste ou supervisão.

## Funcionalidades
- Aquisição de ângulos por meio de sensores MT6701, utilizando comunicação I2C.
- Controle da torre por meio de um motor de passo em modos automático e manual.
- Controle da pá por meio de servomotor, com atuação baseada em parâmetros de vento e ângulo relativo.
- Comunicação via Wi-Fi e MQTT para recepção de comandos e envio de dados de telemetria.
- Interface web para visualização da frota e acompanhamento do estado operacional dos equipamentos.
- Definição de modos de operação:
  - 0: automático, com base em sensores físicos.
  - 1: manual, por meio de comandos remotos.
  - 2: externo, utilizando dados externos recebidos via MQTT.

## Arquitetura do sistema
O projeto é estruturado em duas camadas principais:

1. Firmware embarcado
   - main.c: implementação do loop principal de controle e telemetria.
   - sensor_angulo.c/.h: aquisição de ângulo, calibração de sensores, cálculo do ângulo relativo e acionamento do motor da torre.
   - controle_pa.c/.h: leitura de entrada de vento, cálculo de potência e controle do servomotor da pá.
   - rede.c/.h: inicialização da interface Wi-Fi, conexão MQTT e processamento de mensagens recebidas.

2. Camada de supervisão
   - index.js: ponte de comunicação entre MQTT e Socket.IO para disponibilização de dados em tempo real.
   - frota.html e index.html: interfaces web para visualização da frota e controle remoto.
   - models/aerogerador.js: modelo de persistência associado à integração com MongoDB.

## Requisitos
- Placa ESP32, modelo esp32doit-devkit-v1.
- Sensores de ângulo MT6701.
- Motor de passo para posicionamento da torre.
- Servomotor para controle da pá.
- Acesso a rede Wi-Fi e broker MQTT.
- Node.js 18 ou superior para a camada de supervisão.
- PlatformIO Core ou extensão PlatformIO no VS Code.

## Instalação
1. Clone o repositório:
   ```bash
   git clone git@gitlab.com:Joao_Cisotto/projetodecontroleaerogerador.git
   cd projetodecontroleaerogerador
   ```

2. Instale as dependências da camada Node.js:
   ```bash
   npm install
   ```

3. Ajuste as configurações do firmware em platformio.ini e em src/rede_comunicacao/rede.c:
   - porta de upload da ESP32;
   - SSID e senha da rede Wi-Fi;
   - URI, usuário e senha do broker MQTT;
   - identificador do aerogerador (ID_AEROGERADOR).

## Utilização
### Compilação e gravação do firmware
No diretório do projeto, execute:
```bash
pio run
pio run --target upload
pio device monitor
```

### Inicialização da camada de supervisão
```bash
node index.js
```

A interface web pode ser acessada em:
```text
http://localhost:3000/frota.html
```

### Funcionamento do ajuste de posição da torre e da pá
O sistema ajusta a posição da torre e da pá de forma automática para manter o aerogerador alinhado com a condição de operação e para proteger os componentes mecânicos.

#### Ajuste da torre
A torre é movimentada por um motor de passo com base no ângulo relativo calculado entre a biruta e a torre. O firmware lê os ângulos de ambos os sensores, calcula a diferença entre eles e, se essa diferença estiver fora da faixa de tolerância de aproximadamente $\pm 20^{\circ}$, realiza o movimento necessário para reduzir esse erro. Esse ajuste é feito porque o alinhamento entre a torre e a biruta é fundamental para que o aerogerador fique corretamente orientado em relação à direção de referência.

No modo automático, a correção é feita diretamente a partir dos sensores físicos. No modo externo (modo 2), a leitura da biruta é substituída pelo valor recebido via MQTT, calculado como $360^{\circ} - \text{angulo externo}$, para que o sistema continue operando com os dados do canal externo sem depender dos sensores locais.

#### Ajuste da pá
A pá é controlada por um servomotor e sua posição é definida a partir da intensidade do vento e do ângulo relativo atual. O firmware converte a entrada de vento em uma porcentagem e, com base nessa referência, escolhe um ângulo alvo para a pá:
- para vento baixo, a pá assume um ângulo de aproximadamente $45^{\circ}$;
- para vento intermediário, o ângulo é reduzido para cerca de $15^{\circ}$;
- para vento alto, o ângulo é elevado para cerca de $90^{\circ}$.

Essa lógica é utilizada porque a posição da pá precisa variar com a intensidade do vento: em ventos fracos, a pá deve permanecer em uma configuração mais equilibrada; em ventos médios, o sistema busca maior eficiência; e em ventos fortes, a pá é posicionada para reduzir a carga e proteger o mecanismo. O movimento do servomotor é feito de forma gradual, em passos pequenos, para evitar alterações bruscas e garantir uma atuação mais segura.

No modo manual, a posição da pá pode também ser definida diretamente por comando remoto, permitindo que o operador escolha o ângulo desejado quando necessário.

### Protocolos e tópicos MQTT
O firmware publica e subscreve os seguintes tópicos:
- aerogerador: telemetria em formato JSON contendo ângulo  da torre, ângulo da  biruta, ângulo relativo, posição da pá e potência.
- aerogerador/local: identificação estática do equipamento.
- aerogerador/comandos e aerogerador/controle: comandos remotos para alteração de modo de operação, calibração e definição de ângulos-alvo.
- climatic: dados externos de velocidade e ângulo, recebidos de um sistema associado. O nome do canal no firmware atual é climatic; se o outro sistema usar outro nome, altere o literal no código em src/rede_comunicacao/rede.c nas linhas onde há:
```c
esp_mqtt_client_subscribe(client, "climatic", 0);
```
e
```c
else if (strncmp(event->topic, "climatic", event->topic_len) == 0) {
```

Modo externo (modo 2):
- Quando o modo de operação for 2, o firmware passa a usar os dados externos recebidos via MQTT para o controle do aerogerador.
- Para que o funcionamento seja seguro, a mensagem do canal externo deve conter, no mínimo, os campos numéricos abaixo:
```json
{
  "vel": 8.5,
  "ang": 35.2
}
```
- vel: velocidade externa em m/s, usada para calcular a referência de vento da pá.
- ang: ângulo externo em graus, usado para corrigir o ângulo da torre.
- Faixa de velocidade para o modo externo: de 0 a 4 m/s. Valores abaixo de 0 m/s são tratados como 0 m/s e valores acima de 4 m/s são saturados para 4 m/s, para evitar entradas inconsistentes.
- Essa faixa é aplicada na função converter_vento_climatico, em src/controle_pa/controle_pa.c. Para alterar a faixa, edite os limites presentes nessa função:
```c
if (vel_ms > 4.0) vel_ms = 4.0;
if (vel_ms < 0.0) vel_ms = 0.0;
```
- Recomenda-se que os valores sejam numéricos, válidos e dentro de faixas esperadas, para evitar comandos inconsistentes.

Mensagens de comando e controle:
- Os tópicos aerogerador/comandos e aerogerador/controle recebem mensagens em formato JSON para alterar o comportamento do aerogerador.
- Apenas mensagens cujo campo id corresponda ao identificador desta unidade são processadas, o que evita que um comando destinado a outro equipamento seja aplicado indevidamente.
- Exemplo de mensagem de comando:
```json
{
  "id": 2,
  "modo_operacao": 1,
  "calibrar": 0,
  "gerador": 45.0,
  "helice": 15.0
}
```
- id: identifica qual aerogerador deve aceitar o comando.
- modo_operacao: define o modo de operação, sendo 0 automático, 1 manual e 2 externo.
- calibrar: quando recebe 1, inicia o processo de calibração do sistema.
- gerador: define o ângulo alvo da torre no modo manual.
- helice: define o ângulo alvo da pá no modo manual.

Exemplo de mensagem de telemetria do aerogerador:
```json
{
  "id": 2,
  "torre": 45.2,
  "biruta": 60.8,
  "relativo": 15.6,
  "pa": 30,
  "potencia": 12.4
}
```
- id: identificador do aerogerador.
- torre: ângulo atual da torre.
- biruta: leitura do sensor da biruta.
- relativo: ângulo relativo calculado.
- pa: posição da pá (valor de atuação/controle).
- potencia: potência estimada ou calculada.

## Vídeos e imagens do funcionamento do projeto

Para demostrar o funcionamento do projeto, foi fotografada a sua montagem:

<img src="./imagens/Aerogerador.jpeg" width="400" alt="Esquema do Aerogerador">

Além disso, para confimação do funcionamento do projeto, realizou-se o vídeo apresentado abaixo:

![Demonstração do Painel](./imagens/Aerogerador_vid.mp4)

## Membros

João Augusto Marcon de Castro n°14747152

João Pedro Muto Cisotto n°14761684

Vitor Gabriel Saturnino de Melo n°14611599

Brunno Santos Orquisa de Carvalho n°14562188

## Licença
Este projeto está licenciado conforme a definição apresentada no arquivo LICENSE.