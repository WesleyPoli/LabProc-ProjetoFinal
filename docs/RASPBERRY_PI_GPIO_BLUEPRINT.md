# Mapeamento das GPIOs da Raspberry Pi

Todos os números apresentados utilizam a numeração **BCM**, e não a numeração física do conector.

## Ponte H

| Canal | Entrada da ponte H | GPIO BCM | Pino físico |
|---|---|---:|---:|
| Motor esquerdo | ENA | 16 | 36 |
| Motor esquerdo | IN1 | 20 | 38 |
| Motor esquerdo | IN2 | 21 | 40 |
| Motor direito | IN3 | 26 | 37 |
| Motor direito | IN4 | 19 | 35 |
| Motor direito | ENB | 13 | 33 |

Os pinos `ENA` e `ENB` recebem PWM em software para controlar a velocidade dos motores. Os demais pinos definem o sentido de rotação.

## Sensor HC-SR04

| Sinal | GPIO BCM | Pino físico |
|---|---:|---:|
| TRIG | 23 | 16 |
| ECHO | 24 | 18 |

A conexão do `ECHO` deve passar por um divisor de tensão de 5 V para aproximadamente 3,3 V. Um resistor de 1 kOhm entre o `ECHO` e o nó da GPIO, combinado com um resistor de 2 kOhm entre esse nó e o GND, produz a redução necessária.

## Sentido dos motores

### Motor esquerdo

| IN1 | IN2 | Resultado |
|---:|---:|---|
| 1 | 0 | avanço |
| 0 | 1 | ré |
| 0 | 0 | parado/livre |

A velocidade do motor esquerdo é controlada pelo `ENA`.

### Motor direito

| IN3 | IN4 | Resultado |
|---:|---:|---|
| 1 | 0 | avanço |
| 0 | 1 | ré |
| 0 | 0 | parado/livre |

A velocidade do motor direito é controlada pelo `ENB`.

Caso a montagem física resulte em um motor invertido, a aplicação pode ser executada com `--invert-left` e/ou `--invert-right`.

## Alimentação e segurança elétrica

- Utilizar uma fonte externa adequada para os motores.
- Não alimentar os motores diretamente pela Raspberry Pi.
- Compartilhar o GND entre Raspberry Pi, lógica da ponte H, fonte dos motores e HC-SR04.
- Confirmar que as entradas lógicas da ponte H reconhecem 3,3 V.
- Não conectar a saída de 5 V do `ECHO` diretamente a uma GPIO.
- Manter os motores parados durante a inicialização e antes de alterar o sentido.

## Acesso às GPIOs no software

O projeto acessa os registradores GPIO por meio de `/dev/gpiomem`. O usuário que executa a aplicação deve pertencer ao grupo `gpio`:

```bash
sudo usermod -aG gpio "$USER"
sudo reboot
```

A implementação utiliza uma estratégia de *break-before-make*: os sinais de habilitação são desligados antes da alteração dos pinos de direção, reduzindo o risco de comutação indevida na ponte H.
