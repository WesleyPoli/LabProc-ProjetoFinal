<style>
:root {
  --title-font: Georgia, "Times New Roman", serif;
  --body-font: Inter, "Segoe UI", Roboto, Arial, sans-serif;
  --mono-font: "Cascadia Code", "Fira Code", Consolas, monospace;
  --primary: #16324f;
  --secondary: #2a628f;
  --accent: #3a8d8f;
  --soft: #eef5f8;
  --border: #cbdbe5;
  --text: #1f2933;
  --muted: #5c6b77;
}

body {
  font-family: var(--body-font);
  color: var(--text);
  line-height: 1.65;
  max-width: 980px;
  margin: 0 auto;
  padding: 32px;
}

h1, h2, h3, h4 {
  font-family: var(--title-font);
  color: var(--primary);
  letter-spacing: -0.02em;
}

h2 {
  margin-top: 2.2rem;
  padding-bottom: 0.35rem;
  border-bottom: 2px solid var(--border);
}

h3 {
  color: var(--secondary);
}

table {
  width: 100%;
  border-collapse: collapse;
  margin: 1.2rem 0 1.8rem;
  font-size: 0.96rem;
}

th {
  background: var(--primary);
  color: white;
  text-align: left;
  padding: 12px;
}

td {
  border: 1px solid var(--border);
  padding: 12px;
  vertical-align: top;
}

tr:nth-child(even) td {
  background: #f8fbfc;
}

code, pre {
  font-family: var(--mono-font);
}

.hero {
  padding: 38px 34px;
  margin-bottom: 28px;
  border-radius: 18px;
  color: white;
  background: linear-gradient(135deg, #16324f 0%, #2a628f 62%, #3a8d8f 100%);
  box-shadow: 0 12px 30px rgba(22, 50, 79, 0.22);
}

.hero h1 {
  color: white;
  margin: 0 0 10px;
  font-size: 2.45rem;
}

.hero p {
  margin: 0;
  max-width: 780px;
  font-size: 1.06rem;
  opacity: 0.95;
}

.badges {
  margin-top: 18px;
}

.badge {
  display: inline-block;
  margin: 4px 7px 0 0;
  padding: 6px 11px;
  border-radius: 999px;
  background: rgba(255,255,255,0.17);
  border: 1px solid rgba(255,255,255,0.28);
  font-size: 0.84rem;
  font-weight: 600;
}

.summary {
  background: var(--soft);
  border-left: 5px solid var(--accent);
  border-radius: 8px;
  padding: 18px 20px;
  margin: 1.4rem 0 2rem;
}

.card-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(210px, 1fr));
  gap: 14px;
  margin: 1.2rem 0 1.8rem;
}

.card {
  border: 1px solid var(--border);
  border-radius: 12px;
  padding: 16px;
  background: #ffffff;
  box-shadow: 0 4px 12px rgba(22, 50, 79, 0.07);
}

.card strong {
  display: block;
  color: var(--primary);
  font-family: var(--title-font);
  font-size: 1.05rem;
  margin-bottom: 6px;
}

.note {
  background: #fff8e8;
  border: 1px solid #f0d59a;
  border-radius: 10px;
  padding: 14px 16px;
  margin: 1.2rem 0;
}

.footer {
  margin-top: 3rem;
  padding-top: 1rem;
  border-top: 1px solid var(--border);
  color: var(--muted);
  font-size: 0.86rem;
  text-align: center;
}
</style>

<div class="hero">
  <h1>Veículo Operado Remotamente com Sistema Anticolisão</h1>
  <p>
    Relatório de planejamento, arquitetura, requisitos técnicos e etapas de desenvolvimento
    de um veículo controlado por Wi-Fi, baseado em Raspberry Pi e equipado com sensor ultrassônico.
  </p>

  <div class="badges">
    <span class="badge">Raspberry Pi</span>
    <span class="badge">Controle via Wi-Fi</span>
    <span class="badge">Motores DC</span>
    <span class="badge">Sensor HC-SR04</span>
    <span class="badge">Servidor web embarcado</span>
  </div>
</div>

<div class="summary">

### Resumo executivo

O projeto propõe o desenvolvimento de um veículo operado remotamente por meio de uma interface web acessada em um smartphone. O **Raspberry Pi** será a unidade central de processamento, responsável por hospedar o servidor web, interpretar os comandos enviados pelo usuário, acionar os motores por meio de uma **Ponte H** e monitorar continuamente a distância de obstáculos com um **sensor ultrassônico HC-SR04**.

Como mecanismo de segurança, o sistema deverá interromper automaticamente a movimentação sempre que um obstáculo for detectado abaixo da distância crítica definida ou quando a conexão com o dispositivo de controle for perdida por mais de dois segundos.

</div>

## 1. Introdução

Este relatório apresenta o planejamento e os requisitos para o desenvolvimento de um **veículo operado remotamente com sistema anticolisão**.

A solução utiliza um Raspberry Pi como unidade central de processamento e integra três funções principais:

- controle dos atuadores responsáveis pela movimentação;
- leitura de variáveis físicas por meio de sensores;
- comunicação sem fio com uma interface de controle.

A pilotagem será realizada por comandos enviados via Wi-Fi a partir de um smartphone. Para isso, o próprio Raspberry Pi hospedará um servidor web embarcado, acessível pelo navegador do usuário.

Paralelamente ao controle remoto, o veículo contará com uma camada autônoma de proteção. Um sensor ultrassônico monitorará continuamente a região frontal e interromperá a aceleração dos motores caso seja detectado um obstáculo dentro da distância mínima de segurança.

## 2. Motivação

O projeto possui relevância prática e acadêmica.

<div class="card-grid">
  <div class="card">
    <strong>Aplicação prática</strong>
    Simular uma solução de navegação e operação em ambientes remotos, restritos ou de difícil acesso para seres humanos.
  </div>

  <div class="card">
    <strong>Aprendizado técnico</strong>
    Consolidar conhecimentos sobre processamento embarcado, controle de motores, leitura de sensores e comunicação em rede.
  </div>

  <div class="card">
    <strong>Integração de sistemas</strong>
    Reunir hardware, software, rede e mecanismos de segurança em uma única aplicação funcional.
  </div>
</div>

## 3. Visão geral do projeto

O veículo receberá comandos de movimentação por meio de uma rede Wi-Fi criada pelo próprio Raspberry Pi.

O fluxo básico de operação será o seguinte:

```text
Smartphone
    │
    │ Comandos via navegador e Wi-Fi
    ▼
Servidor web no Raspberry Pi
    │
    ├──► Ponte H ───► Motores DC ───► Movimentação do veículo
    │
    └──► Sensor HC-SR04 ───► Leitura da distância frontal
                                  │
                                  └──► Parada automática em situação de risco
```

O usuário acessará o endereço IP do veículo pelo navegador do celular e utilizará botões de direção para controlar seus movimentos.

Ao mesmo tempo, o sensor ultrassônico realizará leituras contínuas da distância frontal. Quando a distância medida for inferior ao limite previamente configurado, o Raspberry Pi deverá interromper os motores, mesmo que o usuário continue enviando comandos de avanço.

## 4. Arquitetura do sistema

A arquitetura do projeto pode ser organizada em cinco camadas funcionais:

| Camada | Elemento principal | Função |
|---|---|---|
| **Interface** | Smartphone e navegador | Permitir que o usuário envie comandos de movimentação. |
| **Comunicação** | Rede Wi-Fi em modo ponto de acesso | Conectar diretamente o smartphone ao veículo. |
| **Processamento** | Raspberry Pi | Executar o sistema operacional, o servidor web e a lógica de controle. |
| **Atuação** | Ponte H e motores DC | Converter os sinais de controle em movimento físico. |
| **Sensoriamento e segurança** | Sensor HC-SR04 | Medir a distância frontal e impedir colisões. |

## 5. Especificação técnica e componentes

| Categoria | Componente ou especificação sugerida | Papel no projeto |
|---|---|---|
| **Processador** | Raspberry Pi | Executar o sistema operacional Linux, o servidor web e a lógica de controle do veículo. |
| **Atuadores** | 2 a 4 motores DC com rodas | Produzir a tração e movimentar fisicamente o veículo. |
| **Controlador de potência** | Ponte H | Utilizar os sinais de baixa potência do Raspberry Pi para controlar a energia fornecida aos motores. |
| **Sensor** | Sensor ultrassônico HC-SR04 | Calcular a distância de obstáculos e auxiliar na prevenção de colisões. |
| **Chassi** | Estrutura em acrílico ou placa rígida | Sustentar e organizar o Raspberry Pi, os motores, o sensor e os demais componentes. |

<div class="note">

**Observação de projeto:** a alimentação dos motores não deve ser retirada diretamente do Raspberry Pi. O circuito de potência deverá utilizar uma fonte independente, com aterramento comum quando necessário para a referência dos sinais de controle.

</div>

## 6. Requisitos do projeto

### 6.1 Requisitos de hardware

| Código | Requisito | Descrição |
|---|---|---|
| **RH-01** | Alimentação dupla e isolada | O sistema deverá utilizar uma fonte de 5 V dedicada ao Raspberry Pi e outra fonte, suporte de pilhas ou bateria LiPo para os motores. |
| **RH-02** | Controle de potência | Os motores deverão ser acionados por uma Ponte H compatível com a corrente exigida pelo conjunto de motores. |
| **RH-03** | Sensoriamento frontal | O sensor HC-SR04 deverá ser instalado em posição adequada para monitorar a área frontal do veículo. |

### 6.2 Requisitos de software

| Código | Requisito | Descrição |
|---|---|---|
| **RS-01** | Servidor web embarcado | O Raspberry Pi deverá hospedar a interface responsável pelo controle do veículo. |
| **RS-02** | Latência de comunicação | O intervalo entre o acionamento de um botão no celular e a resposta do motor deverá ser inferior a **200 ms**. |
| **RS-03** | Integração dos módulos | Os códigos de controle dos motores, leitura do sensor e servidor web deverão funcionar como uma única aplicação. |

### 6.3 Requisitos de rede

| Código | Requisito | Descrição |
|---|---|---|
| **RR-01** | Modo ponto de acesso | O Raspberry Pi deverá criar sua própria rede Wi-Fi, permitindo a operação do veículo sem depender de um roteador externo. |
| **RR-02** | Acesso pelo navegador | O usuário deverá controlar o veículo acessando o endereço IP do Raspberry Pi pelo smartphone. |

### 6.4 Requisitos de segurança

| Código | Requisito | Descrição |
|---|---|---|
| **RG-01** | Prevenção de colisão | O sistema deverá impedir o avanço do veículo quando um obstáculo estiver abaixo da distância crítica configurada. |
| **RG-02** | Tratamento de perda de sinal | Caso a comunicação com o smartphone seja interrompida por mais de **2 segundos**, os motores deverão ser desligados automaticamente. |
| **RG-03** | Estado seguro de inicialização | Ao ser ligado ou reiniciado, o sistema deverá manter os motores parados até receber um comando válido. |

## 7. Lógica de funcionamento

A lógica geral de controle deverá seguir a sequência abaixo:

1. Inicializar o Raspberry Pi, os pinos de entrada e saída, o sensor e o servidor web.
2. Criar a rede Wi-Fi em modo ponto de acesso.
3. Aguardar a conexão do smartphone.
4. Receber comandos de direção por meio da interface web.
5. Ler continuamente a distância medida pelo sensor HC-SR04.
6. Verificar se existe obstáculo dentro da distância mínima de segurança.
7. Autorizar ou bloquear o acionamento dos motores.
8. Monitorar o tempo desde o último comando recebido.
9. Parar os motores se a conexão for perdida por mais de dois segundos.

### Regra simplificada de segurança

```text
SE distância < limite_de_segurança:
    parar motores
SENÃO SE tempo_sem_comunicação > 2 segundos:
    parar motores
SENÃO:
    executar comando recebido
```

## 8. Etapas de desenvolvimento

### Etapa 1 — Validação do Raspberry Pi

- Verificar a inicialização do sistema operacional.
- Confirmar o funcionamento das interfaces GPIO.
- Testar a conectividade de rede.

### Etapa 2 — Controle dos motores

- Desenvolver um script para acionar a Ponte H.
- Implementar movimentos pré-definidos:
  - avanço;
  - ré;
  - giro à esquerda;
  - giro à direita;
  - parada.

### Etapa 3 — Leitura do sensor ultrassônico

- Desenvolver um script para leitura do HC-SR04.
- Exibir a distância medida no terminal.
- Avaliar a estabilidade das medições.
- Definir a distância crítica de segurança.

### Etapa 4 — Servidor web e interface móvel

- Criar o servidor web no Raspberry Pi.
- Desenvolver uma interface com botões de controle.
- Testar a comunicação entre o smartphone e o veículo.
- Medir a latência de resposta.

### Etapa 5 — Integração final

- Unificar o controle dos motores, a leitura do sensor e o servidor web.
- Implementar a lógica de parada automática.
- Implementar o tratamento de perda de conexão.
- Realizar testes de campo e corrigir falhas.

## 9. Critérios de validação

O projeto poderá ser considerado funcional quando atender aos seguintes critérios:

| Critério | Condição de aprovação |
|---|---|
| **Controle remoto** | O veículo responde corretamente aos comandos enviados pelo smartphone. |
| **Tempo de resposta** | A latência entre comando e movimento permanece abaixo de 200 ms. |
| **Anticolisão** | O veículo interrompe o avanço antes de atingir um obstáculo. |
| **Perda de sinal** | Os motores param após, no máximo, 2 segundos sem comunicação. |
| **Autonomia de rede** | O controle funciona sem necessidade de roteador externo. |
| **Integração** | Todos os módulos executam simultaneamente em uma única aplicação. |

## 10. Conclusão

A proposta reúne conceitos de sistemas embarcados, redes de computadores, eletrônica de potência, programação e sensoriamento.

O Raspberry Pi centraliza o processamento e a comunicação, enquanto a Ponte H realiza o acionamento dos motores e o sensor HC-SR04 fornece as informações necessárias para a prevenção de colisões.

A divisão do desenvolvimento em etapas reduz a complexidade de integração e permite validar cada subsistema separadamente antes dos testes finais. O resultado esperado é um veículo controlável por smartphone, independente de infraestrutura externa de rede e capaz de interromper automaticamente sua movimentação em situações de risco.

<div class="footer">
  Relatório técnico elaborado a partir da especificação original do projeto.
</div>
