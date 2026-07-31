<div align="center">

### PCS3732 — Laboratório de Processadores

# Veículo Operado Remotamente com Sistema Anticolisão

</div>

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

A estrutura de diretórios do projeto ainda não foi especificada no material disponível.

Esta seção deverá ser atualizada de acordo com a organização real do repositório, indicando onde estão:

- o código do servidor web;
- o código de controle dos motores;
- o código de leitura do sensor;
- os arquivos da interface de controle;
- os arquivos de configuração;
- a documentação do projeto.

Não foram definidos nomes de pastas ou arquivos no planejamento original. Por isso, nenhuma estrutura específica é apresentada neste README.

## Como executar o projeto

O material disponível descreve o funcionamento esperado do sistema, mas ainda não informa:

- a linguagem de programação utilizada;
- as bibliotecas necessárias;
- o nome do arquivo principal;
- os comandos de instalação;
- o comando de inicialização da aplicação;
- os pinos GPIO utilizados;
- o endereço IP adotado pelo Raspberry Pi;
- a configuração exata do ponto de acesso Wi-Fi.

Por esse motivo, ainda não é possível indicar um comando exato para executar o software.

O procedimento geral previsto é:

1. Montar o Raspberry Pi, a Ponte H, os motores e o sensor HC-SR04 no chassi.
2. Alimentar o Raspberry Pi com uma fonte de 5 V.
3. Alimentar os motores com uma fonte separada.
4. Inicializar o Raspberry Pi.
5. Executar a aplicação responsável pelo servidor web, pelos motores e pelo sensor.
6. Conectar o smartphone à rede Wi-Fi criada pelo Raspberry Pi.
7. Acessar o endereço IP do veículo pelo navegador.
8. Utilizar os botões da interface para controlar a movimentação.

Os comandos exatos deverão ser adicionados a esta seção após a definição da implementação do software.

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
