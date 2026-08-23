# Protocolo de controle por WebSocket

## Endpoint

```text
ws://<host>:<porta>/ws
```

Quando a interface é aberta por HTTPS, o navegador utiliza automaticamente:

```text
wss://<host>/ws
```

A porta interna padrão do backend é `8080`. Os quadros enviados pelo navegador ao servidor devem estar mascarados, conforme o protocolo WebSocket. O servidor embarcado aceita quadros de texto não fragmentados com até 16 KiB.

HTTP é utilizado somente para entregar a aplicação Web e responder a `GET /health`. Os comandos de condução e a telemetria utilizam exclusivamente WebSocket.

## Conexão e posse do controle

Após a atualização da conexão para WebSocket, o servidor envia:

```json
{
  "type": "hello",
  "clientId": 1,
  "serverTime": 123456789,
  "watchdogMs": 600
}
```

O navegador solicita posse exclusiva do controle com:

```json
{"type":"claim"}
```

Em caso de sucesso:

```json
{"type":"controlGranted"}
```

Se outro cliente já estiver controlando o veículo:

```json
{"type":"controlDenied","ownerClientId":1}
```

Outros navegadores podem permanecer conectados e visualizar a telemetria, mas seus comandos de condução são ignorados enquanto não possuírem a concessão de controle.

## Comando de controle

```json
{
  "type": "control",
  "sequence": 42,
  "throttle": 0.65,
  "steering": -0.20,
  "mode": "tilt"
}
```

- `throttle`: de `-1.0`, ré máxima, até `+1.0`, avanço máximo;
- `steering`: de `-1.0`, direção para a direita, até `+1.0`, direção para a esquerda;
- `sequence`: número sequencial crescente do cliente;
- `mode`: campo opcional para diagnóstico do modo utilizado.

Os valores são limitados ao intervalo `[-1.0, +1.0]`. Comandos enviados por um cliente sem posse do controle são ignorados.

O navegador envia comandos a cada 40 ms. Se comandos válidos deixarem de chegar por 600 ms, o servidor para os motores e revoga a posse do controle.

## Intertravamento do HC-SR04

Quando o sensor frontal habilitado mede uma distância igual ou inferior ao limite de parada, ou quando não existe uma leitura válida e recente:

- comandos de avanço são transformados em zero;
- comandos de pivô são transformados em zero;
- comandos de ré permanecem disponíveis;
- a direção durante a ré é limitada para que nenhuma roda receba comando de avanço.

O bloqueio permanece ativo até que a distância alcance o limite de liberação configurado.

## Liberação e parada de emergência

Liberação normal da posse:

```json
{"type":"release"}
```

Parada de emergência, aceita de qualquer cliente conectado:

```json
{"type":"stop"}
```

Evento de revogação:

```json
{"type":"controlRevoked","clientId":1,"reason":"emergencyStop"}
```

Quando a revogação é causada pelo tempo limite, o motivo é `watchdog`.

## Ping e medição de conexão

Cliente:

```json
{"type":"ping","clientTime":1234.5}
```

Servidor:

```json
{"type":"pong","clientTime":1234.5,"serverTime":987654321}
```

Esse mecanismo permite que a interface estime a latência da comunicação e identifique atrasos de telemetria.

## Telemetria

A telemetria é publicada a 10 Hz:

```json
{
  "type": "telemetry",
  "tick": 125,
  "clients": 1,
  "commandAgeMs": 25,
  "sourceActive": true,
  "driver": "GPIO",
  "hardwareReady": true,
  "hardwareError": "",
  "requested": {
    "sequence": 42,
    "throttle": 0.65,
    "steering": -0.20
  },
  "corrected": {
    "throttle": 0.0,
    "steering": 0.0
  },
  "wheels": {
    "left": 0.0,
    "right": 0.0
  },
  "bridge": {
    "leftPwm": 0,
    "rightPwm": 0,
    "leftIn1": false,
    "leftIn2": false,
    "rightIn1": false,
    "rightIn2": false
  },
  "ultrasonic": {
    "enabled": true,
    "ready": true,
    "valid": true,
    "distanceCm": 8.4,
    "ageMs": 22,
    "error": "",
    "stopDistanceCm": 10.0,
    "releaseDistanceCm": 12.0,
    "forwardBlocked": true
  },
  "avoidance": {
    "active": true,
    "forwardBlocked": true,
    "reason": "front obstacle at stop distance: reverse only"
  }
}
```

`distanceCm` recebe `null` quando não existe medição válida e recente. Nessa situação, se o sensor estiver habilitado, `forwardBlocked` permanece verdadeiro por segurança.

## Endpoint de diagnóstico

O endpoint abaixo permite verificar se o servidor HTTP/WebSocket está ativo:

```text
GET /health
```

Exemplo de resposta:

```json
{
  "status": "ok",
  "transport": "websocket",
  "bind": "127.0.0.1",
  "port": 8080,
  "websocketPath": "/ws"
}
```
