# Sensor frontal de obstáculos HC-SR04

## Regra de controle implementada

O intertravamento frontal é ativado quando uma leitura válida de distância é igual ou inferior a **10 cm**. Enquanto o bloqueio estiver ativo:

1. o comando de avanço é forçado para zero;
2. o comando de giro sem marcha à ré também é forçado para zero;
3. a marcha à ré permanece disponível;
4. a direção durante a ré é limitada para que nenhuma das rodas receba um comando positivo, evitando que uma roda avance em direção ao obstáculo;
5. o bloqueio somente é liberado quando a distância é igual ou superior a **12 cm**;
6. uma leitura ausente, inválida ou desatualizada provoca comportamento seguro, mantendo apenas a marcha à ré disponível.

Os limiares podem ser alterados na execução:

```bash
--stop-distance-cm 10 --release-distance-cm 12
```

A diferença entre 10 cm e 12 cm funciona como uma **histerese**, impedindo que o sistema alterne rapidamente entre bloqueado e liberado quando a leitura oscila próxima do limite.

## Mapeamento BCM padrão

- `TRIG`: BCM 23, pino físico 16;
- `ECHO`: BCM 24, pino físico 18.

Os pinos podem ser alterados na linha de comando:

```bash
--trig-pin 17 --echo-pin 27
```

Ao iniciar o modo integrado, o programa verifica se os pinos do sensor entram em conflito com algum pino utilizado pela ponte H. Havendo conflito, a execução é interrompida com uma mensagem de erro.

## Ligação elétrica

```text
Raspberry Pi 5 V ---------------- HC-SR04 VCC
Raspberry Pi GND ---------------- HC-SR04 GND
BCM GPIO 23 --------------------- HC-SR04 TRIG

HC-SR04 ECHO ---- 1 kOhm ----+---- BCM GPIO 24
                             |
                           2 kOhm
                             |
Raspberry Pi GND ------------+
```

A saída `ECHO` do HC-SR04 opera próxima de 5 V. Como as GPIOs da Raspberry Pi são entradas de 3,3 V, o sinal deve passar obrigatoriamente por um divisor de tensão ou conversor de nível antes de alcançar a GPIO.

## Implementação da medição

A classe `HcSr04Sensor` executa as medições em uma thread própria. O procedimento:

- envia um pulso curto no pino `TRIG`;
- aguarda a borda de subida do `ECHO`, com tempo limite;
- mede o período em que o `ECHO` permanece em nível alto;
- converte a duração do pulso em distância usando velocidade do som de 343 m/s;
- limita a frequência de amostragem para evitar disparos excessivamente próximos;
- considera uma leitura desatualizada após 350 ms sem nova medição válida.

A distância é calculada por:

```text
distância = duração do ECHO × velocidade do som / 2
```

A divisão por dois considera o percurso de ida e volta da onda sonora entre o sensor e o obstáculo.

A thread dedicada evita que o tempo de espera do sensor interfira no laço principal de controle dos motores, que opera a 50 Hz.

## Sequência recomendada de testes

1. Desconectar os motores ou manter as rodas suspensas.
2. Testar a lógica com `--mock-distance-cm 8`.
3. Testar o sensor real com `--ultrasonic`, sem utilizar `--gpio`.
4. Aproximar lentamente um objeto plano e conferir a distância exibida.
5. Confirmar a mudança para `REVERSE ONLY` a 10 cm.
6. Confirmar que o avanço somente é liberado a partir de 12 cm.
7. Ativar `--gpio` apenas quando o comportamento do sensor estiver estável.
8. Iniciar os testes integrados com velocidade máxima reduzida.
