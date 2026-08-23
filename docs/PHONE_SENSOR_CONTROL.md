# Controle por sensores de movimento do celular

## Fontes de dados utilizadas

A aplicação Web combina dois fluxos de sensores fornecidos pelo navegador:

- `DeviceOrientationEvent`: fornece os ângulos de inclinação do celular, utilizados como sinal principal de direção e aceleração;
- `DeviceMotionEvent`: fornece aceleração com gravidade e velocidade angular do giroscópio.

O valor de orientação é usado como referência principal. Uma estimativa suavizada da gravidade, obtida pelo acelerômetro, é combinada com a orientação, enquanto uma pequena contribuição do giroscópio melhora a resposta em movimentos de curta duração.

A aplicação também remapeia os eixos de acordo com a orientação da tela, permitindo operação em modo retrato e nos dois modos de paisagem.

## Necessidade de HTTPS

As APIs de orientação e movimento são tratadas pelos navegadores como recursos sensíveis e, em muitos dispositivos, somente ficam disponíveis em um **contexto seguro**. Por esse motivo, a interface é publicada por HTTPS por meio do Caddy e a conexão de controle utiliza WSS.

Em navegadores que oferecem `requestPermission()`, a solicitação precisa ocorrer após uma ação explícita do usuário, como o toque no botão de habilitação dos sensores.

## Calibração

A calibração coleta amostras dos valores combinados de inclinação durante aproximadamente 720 ms e armazena a média como posição neutra. Durante esse procedimento, o celular deve permanecer imóvel na mesma posição em que será utilizado para dirigir.

O comando normalizado é calculado aproximadamente por:

```text
inclinação normalizada = (ângulo atual - ângulo neutro) / inclinação máxima
```

Depois disso, o valor passa pelas seguintes etapas:

1. inversão do eixo, quando selecionada pelo usuário;
2. remoção e reescala da zona morta;
3. aplicação do limite de velocidade ou da sensibilidade de direção;
4. suavização exponencial;
5. limitação ao intervalo `[-1, +1]`.

## Modos de controle

A interface disponibiliza dois modos:

- **inclinação:** usa os sensores de movimento do celular;
- **joystick virtual:** usa eventos de toque e não depende da disponibilidade do acelerômetro ou giroscópio.

Os comandos de aceleração (`throttle`) e direção (`steering`) são enviados ao servidor a cada 40 ms, correspondendo a 25 Hz.

## Comportamentos de segurança

- O modo por inclinação não pode ser armado antes da calibração.
- Um fluxo de sensores com mais de 650 ms é considerado desatualizado e provoca desarme no navegador.
- A rotação da tela desarma o controle e exige nova calibração.
- Ocultar ou fechar a página libera a posse do controle no servidor.
- A desconexão do WebSocket desarma imediatamente a interface.
- O botão de parada de emergência envia uma ordem de parada independente do modo ativo.
- O joystick virtual permanece disponível quando os sensores não são suportados ou a permissão é negada.
