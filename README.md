<div align="center">

### PCS3732 — Laboratório de Processadores

# Veículo Operado Remotamente com Sistema Anticolisão

**Grupo C**

</div>

### Integrantes

| Nome | Nº USP |
|---|---:|
| Paulo Emanuel Castagnaro | 11261934 |
| Thomaz Stecca Coelho | 13681634 |
| Wesley Oliveira Cunha | 14612367 |

## Descrição

Este projeto propõe o desenvolvimento de um veículo controlado remotamente por meio de uma interface web acessada pelo navegador de um smartphone.

O **Raspberry Pi** atua como unidade central de processamento, sendo responsável por:

- hospedar o servidor web de controle;
- receber comandos enviados por Wi-Fi;
- acionar os motores DC por meio de uma Ponte H;
- realizar a leitura do sensor ultrassônico HC-SR04;
- interromper o movimento do veículo quando houver risco de colisão;
- parar os motores caso a comunicação com o celular seja perdida por mais de 2 segundos.

O Raspberry Pi deverá criar sua própria rede Wi-Fi em modo ponto de acesso, permitindo que o veículo seja utilizado sem depender de um roteador externo.

## Funcionamento geral

O fluxo previsto para o sistema é:

```text
Smartphone
    │
    │ Comandos enviados pelo navegador
    ▼
Servidor web no Raspberry Pi
    │
    ├── Ponte H ──► Motores DC
    │
    └── Sensor HC-SR04 ──► Verificação da distância frontal
```

Quando o usuário pressiona um botão na interface web, o comando é enviado ao Raspberry Pi, que controla os motores por meio da Ponte H.

Ao mesmo tempo, o sensor HC-SR04 mede continuamente a distância frontal. Caso um obstáculo seja detectado abaixo da distância de segurança configurada, o veículo deverá interromper automaticamente o avanço.

## Componentes previstos

| Componente | Função |
|---|---|
| Raspberry Pi | Executar o sistema operacional, o servidor web e a lógica de controle |
| 2 a 4 motores DC com rodas | Movimentar o veículo |
| Ponte H | Controlar a alimentação e o sentido de rotação dos motores |
| Sensor ultrassônico HC-SR04 | Medir a distância de obstáculos |
| Chassi em acrílico ou placa rígida | Sustentar os componentes do veículo |
| Fonte de 5 V | Alimentar o Raspberry Pi |
| Suporte de pilhas ou bateria LiPo | Alimentar os motores |

## Requisitos principais

- A resposta entre o comando enviado pelo celular e o acionamento do motor deve ocorrer em menos de **200 ms**.
- O Raspberry Pi deve operar como ponto de acesso Wi-Fi.
- O veículo deve parar quando detectar um obstáculo abaixo da distância crítica.
- Os motores devem ser desligados após mais de **2 segundos** sem comunicação com o celular.
- O Raspberry Pi e os motores devem utilizar fontes de alimentação separadas.
- O sistema deve iniciar com os motores parados.

## Organização das pastas

Atualmente, o repositório está organizado da seguinte forma:

```text
projeto/
├── docs/
│   └── relatorio.md
├── src/
├── tests/
└── README.md
```

## Etapas de desenvolvimento

1. Testar o funcionamento do Raspberry Pi.
2. Criar um script para controlar os motores por meio da Ponte H.
3. Criar um script para ler a distância medida pelo HC-SR04.
4. Desenvolver o servidor web e a interface para smartphone.
5. Integrar o controle dos motores, a leitura do sensor e o servidor web em uma única aplicação.
6. Implementar a parada automática por obstáculo ou perda de conexão.
7. Realizar testes de funcionamento e segurança.

## Status

O projeto encontra-se em fase de planejamento e definição dos requisitos.
