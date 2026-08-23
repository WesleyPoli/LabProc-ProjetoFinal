<div align="center">

**PCS3732 - Laboratório de Processadores**

# VEÍCULO OPERADO REMOTAMENTE  
# COM SISTEMA ANTICOLISÃO

**Relatório final do projeto**

<br><br>

**Grupo C**

Paulo Emanuel Castagnaro - Nº USP 11261934  
Thomaz Stecca Coelho - Nº USP 13681634  
Wesley Oliveira Cunha - Nº USP 14612367

<br><br>

**São Paulo**  
**Agosto de 2026**

</div>

<div style="page-break-after: always;"></div>

# Resumo

Este relatório apresenta o desenvolvimento final de um veículo operado remotamente por smartphone, tendo uma Raspberry Pi como unidade central de processamento. A solução integra interface Web responsiva, comunicação bidirecional por WebSocket, controle por inclinação do celular ou joystick virtual, acionamento diferencial de dois motores por ponte H e prevenção de colisões com sensor ultrassônico HC-SR04. A interface é disponibilizada por HTTPS através do Caddy, pois o acesso aos sensores de orientação, acelerômetro e giroscópio do celular depende de contexto seguro em parte dos navegadores móveis. O backend foi implementado em C++17 e opera com laço de controle a 50 Hz, transmissão de comandos a 25 Hz, telemetria a 10 Hz e watchdog de 600 ms. Quando o HC-SR04 detecta distância igual ou inferior a 10 cm, o avanço e o pivô são bloqueados, permanecendo disponível apenas a marcha à ré; a liberação ocorre a partir de 12 cm. Os testes automatizados de compilação, controle anticolisão, servidor HTTP, WebSocket, telemetria, exclusividade de controle, parada de emergência e watchdog foram concluídos com sucesso em ambiente de simulação. O resultado é uma arquitetura modular, observável e orientada a falhas seguras, preparada para execução na Raspberry Pi e validação física no veículo.

# 1. Motivação e justificativa

Veículos operados remotamente constituem uma aplicação didática particularmente adequada para integrar conhecimentos de sistemas embarcados, redes de computadores, programação concorrente, eletrônica de potência e desenvolvimento Web. Em um único protótipo, é necessário resolver problemas de comunicação em tempo real, acionamento de atuadores, leitura de sensores, tratamento de falhas e interação humano-computador.

A motivação central do projeto foi construir um carrinho que pudesse ser controlado diretamente pelo navegador de um smartphone, sem depender de aplicativo móvel nativo. Essa escolha reduz barreiras de instalação e permite utilizar recursos já presentes no telefone, especialmente acelerômetro, giroscópio e orientação do dispositivo. A inclinação do celular fornece uma forma intuitiva de pilotagem, enquanto um joystick virtual funciona como alternativa para aparelhos sem suporte aos sensores ou em situações de diagnóstico.

A comunicação original do protótipo foi substituída por uma arquitetura exclusivamente baseada em WebSocket. O protocolo oferece canal bidirecional persistente sobre TCP, apropriado para o envio frequente de comandos e para o retorno contínuo de telemetria. A remoção de UDP, controle por teclado e interface textual no terminal reduziu caminhos concorrentes de controle e tornou o fluxo do sistema mais coerente: o navegador é a única fonte remota de condução, e o servidor centraliza posse, segurança e monitoramento.

A incorporação do HC-SR04 foi justificada pela necessidade de impedir que um comando humano mantivesse o veículo avançando diante de um obstáculo. O projeto não busca navegação autônoma completa; implementa uma camada local de segurança que prevalece sobre o comando recebido. Essa camada também adota comportamento conservador quando o sensor está habilitado, mas sua leitura é inválida ou antiga: o avanço é bloqueado e apenas a ré permanece disponível.

Por fim, a utilização do Caddy atende a uma restrição prática do navegador. As APIs de orientação e movimento são disponibilizadas como recursos de contexto seguro em diversos navegadores, exigindo HTTPS e uma solicitação de permissão iniciada por interação do usuário. Assim, o Caddy termina a conexão TLS na porta 443 e encaminha HTTP e WebSocket para o backend local na porta 8080.

# 2. Objetivos

## 2.1 Objetivo geral

Desenvolver e integrar um veículo operado remotamente por smartphone, controlado por uma interface Web hospedada na Raspberry Pi, com comunicação por WebSocket, acionamento diferencial de motores e mecanismo frontal de prevenção de colisões baseado no sensor HC-SR04.

## 2.2 Objetivos específicos

- hospedar na Raspberry Pi uma interface Web responsiva acessível pelo navegador do celular;
- disponibilizar a interface por HTTPS e utilizar WSS para os comandos, permitindo o acesso aos sensores de movimento do smartphone;
- converter inclinação, aceleração e rotação do celular em comandos normalizados de aceleração e direção;
- oferecer joystick virtual como alternativa ao controle por movimento;
- implementar posse exclusiva do controle, evitando que dois clientes comandem simultaneamente o veículo;
- controlar dois motores DC por ponte H com velocidade variável, sentido de rotação e possibilidade de inversão lógica de cada lado;
- medir continuamente a distância frontal com o HC-SR04 sem bloquear o laço principal dos motores;
- interromper o avanço a 10 cm, manter apenas a marcha à ré e liberar novamente o avanço a 12 cm;
- parar o veículo quando os comandos deixarem de chegar pelo WebSocket por 600 ms;
- disponibilizar telemetria de rede, comandos, PWM, estado da ponte H, sensor e intertravamento;
- possibilitar testes sem hardware por meio de driver simulado e distância ultrassônica fixa;
- organizar o código em módulos independentes e incluir testes automatizados de segurança e integração.

# 3. Requisitos funcionais

| Código | Requisito funcional | Situação final |
|---|---|---|
| RF-01 | A Raspberry Pi deve servir a interface Web de controle e disponibilizar `GET /health`. | Implementado. |
| RF-02 | O sistema deve aceitar conexões de controle e telemetria em `/ws`, exclusivamente por WebSocket. | Implementado. |
| RF-03 | Um cliente deve solicitar e obter posse exclusiva antes de dirigir; clientes adicionais podem apenas acompanhar a telemetria. | Implementado. |
| RF-04 | A interface deve gerar comandos a partir da inclinação e dos sensores de movimento do celular. | Implementado com calibração, fusão de sinais e remapeamento da tela. |
| RF-05 | A interface deve oferecer joystick virtual independente dos sensores do telefone. | Implementado. |
| RF-06 | O backend deve converter `throttle` e `steering` em comandos diferenciais das rodas e acionar a ponte H. | Implementado. |
| RF-07 | O HC-SR04 deve medir a distância frontal em uma thread própria e fornecer validade, idade e erro da leitura. | Implementado. |
| RF-08 | Distância igual ou inferior a 10 cm deve bloquear avanço e pivô, permitindo somente ré. | Implementado. |
| RF-09 | O bloqueio frontal deve permanecer ativo até que a distância alcance 12 cm. | Implementado com histerese. |
| RF-10 | Leitura inválida ou desatualizada do sensor habilitado deve provocar falha segura em modo somente ré. | Implementado. |
| RF-11 | O sistema deve enviar telemetria periódica contendo comando solicitado, comando corrigido, estado das rodas, PWM, GPIO, sensor e motivo do bloqueio. | Implementado a 10 Hz. |
| RF-12 | Qualquer cliente conectado deve poder solicitar parada de emergência. | Implementado. |
| RF-13 | A ausência de comando válido durante 600 ms deve parar os motores e revogar a posse do controle. | Implementado. |
| RF-14 | O programa deve permitir execução simulada, distância fixa e teste do sensor sem acionar os motores. | Implementado. |
| RF-15 | O Caddy deve encaminhar HTTPS/WSS para o backend local, sem expor diretamente a porta interna na configuração final. | Implementado por `Caddyfile`. |

# 4. Requisitos não funcionais

| Código | Requisito não funcional | Situação final |
|---|---|---|
| RNF-01 | O backend deve ser compilável em ambiente Linux com C++17 e CMake. | Atendido. |
| RNF-02 | O controle deve possuir resposta compatível com pilotagem remota, tendo meta inferior a 200 ms. | Em simulação local, comando até telemetria apresentou mediana de 99,9 ms e máximo de 100,4 ms; a latência física fim a fim ainda depende da rede, ponte H e motores. |
| RNF-03 | O laço de controle deve operar sem ser bloqueado pela medição ultrassônica. | Atendido com laço a 50 Hz e sensor em thread separada. |
| RNF-04 | A comunicação do celular deve usar HTTPS/WSS para fornecer contexto seguro às APIs de movimento. | Atendido com Caddy. |
| RNF-05 | O sistema deve iniciar e encerrar com os motores parados. | Atendido; o driver zera habilitações e direções antes e depois da execução. |
| RNF-06 | Falha de inicialização das GPIOs não deve acionar o hardware e não deve impedir o diagnóstico do servidor. | Atendido por fallback seguro para simulação. |
| RNF-07 | O código deve ser modular, separando interface, protocolo, controle, hardware e sensoriamento. | Atendido pela organização `include/`, `src/`, `web/`, `tests/` e `docs/`. |
| RNF-08 | Não deve existir transporte UDP, TUI ou controle local por teclado na versão final. | Atendido. |
| RNF-09 | A interface deve ser utilizável em telas móveis e exibir estados críticos de forma visível. | Atendido com layout responsivo, telemetria e aviso de obstáculo. |
| RNF-10 | O projeto deve permitir reprodução dos testes sem hardware. | Atendido por driver simulado e `--mock-distance-cm`. |
| RNF-11 | O circuito deve respeitar níveis elétricos da Raspberry Pi. | Atendido na especificação: divisor de tensão no `ECHO`, fonte externa dos motores e GND comum. |
| RNF-12 | O software deve produzir logs e indicadores suficientes para diagnóstico de rede, GPIO e sensor. | Atendido por mensagens de inicialização, `/health`, telemetria e logs de distância. |

# 5. Diagramas e arquitetura do sistema

## 5.1 Arquitetura física

A arquitetura física é composta por smartphone, rede Wi-Fi local, Raspberry Pi, ponte H, motores DC e sensor HC-SR04. O telefone pode estar na mesma rede Wi-Fi da Raspberry Pi ou fornecer o próprio hotspot. O Caddy recebe conexões HTTPS/WSS na porta 443 e encaminha as requisições ao processo C++ em `127.0.0.1:8080`.

<figure>
  <img src="figuras/arquitetura_fisica.png" alt="Arquitetura física do veículo e suas conexões.">
  <figcaption>Arquitetura física do veículo e suas conexões.</figcaption>
</figure>

A ponte H utiliza seis sinais BCM: `ENA=16`, `IN1=20`, `IN2=21`, `IN3=26`, `IN4=19` e `ENB=13`. Os sinais `ENA` e `ENB` recebem PWM em software, enquanto os pares de direção definem avanço, ré ou parada. O sensor utiliza `TRIG=23` e `ECHO=24`. Como o `ECHO` trabalha próximo de 5 V e a entrada da Raspberry Pi é tolerante a 3,3 V, a montagem deve incluir divisor de tensão. Raspberry Pi, sensor, lógica da ponte H e fonte dos motores compartilham a referência de GND, mas os motores usam fonte de potência separada.

## 5.2 Arquitetura de software - modelagem estática

O frontend é composto por HTML, CSS e JavaScript sem framework. O navegador trata permissões, calibração, controle por inclinação, joystick, configuração de sensibilidade, armar/desarmar, parada de emergência e renderização de telemetria. A URL do WebSocket é selecionada automaticamente como `wss://` quando a página usa HTTPS.

No backend, `WebControlServer` implementa entrega de arquivos estáticos, endpoint de saúde, handshake e quadros WebSocket, posse exclusiva, recebimento de comandos, ping/pong, watchdog e transmissão de telemetria. `main.cpp` coordena o laço de 50 Hz, lê o último comando válido, obtém a leitura ultrassônica, chama o controlador e aplica a saída no driver de motores. `CollisionAvoidanceController` realiza mistura diferencial e intertravamento frontal. `HcSr04Sensor` mede a distância em thread própria. A interface `IMotorDriver` permite alternar entre hardware real e simulação.

<figure>
  <img src="figuras/arquitetura_software.png" alt="Arquitetura estática dos módulos de software.">
  <figcaption>Arquitetura estática dos módulos de software.</figcaption>
</figure>

A separação por interfaces permite testar a lógica sem `/dev/gpiomem`. A mesma telemetria é produzida tanto pelo driver simulado quanto pelo driver real, o que simplifica o desenvolvimento da interface e dos testes de integração.

## 5.3 Arquitetura de software - modelagem comportamental

A operação começa quando o usuário abre a interface por HTTPS. No modo por inclinação, o navegador solicita permissão aos sensores e realiza calibração da posição neutra. Em seguida, o cliente solicita a posse exclusiva. Depois da concessão, comandos normalizados são enviados a cada 40 ms.

O servidor considera válido apenas o comando do proprietário atual. A cada ciclo de 20 ms, o backend verifica o watchdog, avalia a leitura do HC-SR04, aplica o intertravamento e produz comandos para as rodas. A telemetria é publicada a cada cinco ciclos, resultando em 10 Hz.

<figure>
  <img src="figuras/fluxo_comportamental.png" alt="Fluxo comportamental do controle e dos mecanismos de segurança.">
  <figcaption>Fluxo comportamental do controle e dos mecanismos de segurança.</figcaption>
</figure>

Quando o bloqueio frontal está ativo, um comando positivo de aceleração resulta em parada. Um comando de pivô também é zerado. Em marcha à ré, a direção é limitada para assegurar que nenhum dos dois motores receba valor positivo. O bloqueio é mantido até 12 cm, evitando oscilações de estado ao redor do limiar de 10 cm.

## 5.4 Fluxo de rede e segurança

O protocolo de controle segue quatro etapas principais:

1. o navegador realiza o handshake WebSocket e recebe mensagem `hello`, contendo `clientId` e `watchdogMs`;
2. o cliente envia `claim` e recebe `controlGranted` ou `controlDenied`;
3. o proprietário envia mensagens `control` com sequência, aceleração e direção;
4. o servidor publica telemetria e aceita `release`, `stop` e `ping`.

O backend aceita quadros de texto não fragmentados e mascarados pelo cliente, com limite de 16 KiB. HTTP é utilizado apenas para arquivos Web e `/health`; toda condução e telemetria ocorre por WebSocket. O Caddy atua como terminação TLS e proxy reverso, preservando a atualização de protocolo necessária ao WebSocket.

# 6. Ferramentas utilizadas

## 6.1 Linguagens

- **C++17:** backend, servidor HTTP/WebSocket, controle diferencial, GPIO, PWM, sensor e telemetria;
- **JavaScript:** sensores do celular, calibração, joystick, estado da interface e cliente WebSocket;
- **HTML5 e CSS3:** estrutura e apresentação da aplicação móvel;
- **Python 3:** teste de integração WebSocket sem dependências externas;
- **Shell script:** compilação e instalação dos serviços.

## 6.2 Bibliotecas, APIs e ferramentas de software

- **Biblioteca padrão do C++ e POSIX:** threads, mutexes, temporização, sockets TCP, acesso a arquivos e mapeamento de memória;
- **CMake e CTest:** configuração, compilação e teste unitário;
- **WebSocket RFC 6455:** comunicação persistente bidirecional entre navegador e Raspberry Pi;
- **DeviceOrientationEvent e DeviceMotionEvent:** aquisição de orientação, acelerômetro e giroscópio;
- **Caddy:** HTTPS/WSS e proxy reverso para `127.0.0.1:8080`;
- **systemd:** execução automática e reinicialização do serviço do carrinho;
- **Git/GitHub:** versionamento incremental, revisão e entrega do código-fonte.

O servidor WebSocket foi implementado no próprio projeto, sem framework de rede externo. Essa decisão reduziu dependências, mas exigiu tratamento explícito de handshake, mascaramento, tamanhos de quadro, encerramento, ping/pong e sincronização entre clientes.

## 6.3 Hardware

| Componente | Função no sistema |
|---|---|
| Raspberry Pi | Executa Linux, servidor, controle, telemetria e acesso às GPIOs. |
| Smartphone | Interface do usuário, sensores de movimento e cliente WebSocket. |
| Ponte H | Controla sentido e potência fornecida aos motores. |
| Dois motores DC | Produzem tração diferencial. |
| HC-SR04 | Mede a distância frontal. |
| Divisor de tensão | Reduz o nível do `ECHO` para a entrada de 3,3 V. |
| Fonte da Raspberry Pi | Alimenta processamento e lógica. |
| Fonte externa dos motores | Fornece corrente adequada aos atuadores. |
| Rede Wi-Fi ou hotspot | Conecta o smartphone à Raspberry Pi. |

# 7. Metodologia de desenvolvimento

O desenvolvimento foi conduzido de forma incremental, com validação isolada dos subsistemas antes da integração. Essa abordagem reduziu a possibilidade de atribuir falhas de hardware a problemas de rede ou de controle.

## 7.1 Etapa 1 - organização e controle básico

A base do projeto foi estruturada em `include/`, `src/`, `web/`, `tests/`, `docs/` e `deploy/`. As estruturas de dados comuns foram centralizadas em `types.hpp`, e o acionamento dos motores foi encapsulado por `IMotorDriver`. Um driver simulado foi mantido desde o início para permitir execução em computadores sem GPIO.

## 7.2 Etapa 2 - servidor WebSocket e interface móvel

O transporte de controle foi consolidado em HTTP/WebSocket. Foram removidos UDP, teclado e TUI. O servidor passou a expor `/health`, localizar automaticamente os arquivos Web, listar endereços de acesso e manter-se disponível em simulação quando o GPIO falha. A interface móvel recebeu reconexão, posse exclusiva, telemetria, joystick, controle por movimento e parada de emergência.

## 7.3 Etapa 3 - controle por sensores do celular

Foram combinados dados de orientação, aceleração com gravidade e velocidade angular. A calibração usa média de amostras da posição neutra. Zona morta, sensibilidade, limite de velocidade, inversão de eixos e suavização podem ser configurados na própria interface. Eventos de ocultação da página, rotação da tela ou envelhecimento dos sensores desarmam o controle.

## 7.4 Etapa 4 - controle físico dos motores

O driver real utiliza `/dev/gpiomem` e `mmap` para configurar e escrever nos registradores GPIO. O PWM é produzido em thread própria, com frequência configurada em 200 Hz na inicialização padrão. Antes de alterar o sentido, os enables são desligados, implementando *break-before-make*. A parada final limpa os sinais e libera o mapeamento de memória.

## 7.5 Etapa 5 - sensor ultrassônico e anticolisão

A medição do HC-SR04 foi implementada em thread própria. Foram adicionados tempos limite para subida e descida do `ECHO`, limites de distância, idade máxima da leitura e mensagens de erro. O controlador recebeu estado de bloqueio com histerese e fail-safe. Também foi criado o parâmetro `--mock-distance-cm`, permitindo validar a regra sem o sensor físico.

## 7.6 Etapa 6 - HTTPS e implantação

O Caddy foi configurado para receber HTTPS/WSS e encaminhar todo o tráfego ao backend local. O projeto inclui script de instalação de serviço systemd, parâmetros para motores e sensor, e instruções de diagnóstico com `curl`, `ss` e `journalctl`.

## 7.7 Estratégia de validação

A validação foi organizada em quatro níveis:

1. **compilação limpa:** verificação do projeto com GCC, CMake e avisos habilitados;
2. **teste unitário:** validação determinística do intertravamento e da mistura de rodas;
3. **teste de integração:** HTTP, handshake WebSocket, posse, comando, telemetria, bloqueio, ré e parada;
4. **teste físico recomendado:** GPIO, direção dos motores, distância real, resposta do navegador e inércia do veículo.

# 8. Testes planejados e resultados obtidos

## 8.1 Casos de teste e rastreabilidade

| ID | Requisitos relacionados | Procedimento | Resultado obtido |
|---|---|---|---|
| T-01 | RNF-01, RNF-07 | Configurar e compilar com `cmake -S . -B build_report` e `cmake --build`. | **Aprovado:** executáveis gerados sem erro. |
| T-02 | RF-08, RF-09, RF-10, RNF-03 | Executar `ctest` com casos de caminho livre, 10 cm, 11 cm, 12 cm, pivô, ré e sensor inválido. | **Aprovado:** 1/1 teste unitário passou. |
| T-03 | RF-01, RF-02 | Iniciar backend e consultar `/health` e `/`. | **Aprovado:** HTTP 200, status `ok` e página carregada. |
| T-04 | RF-03, RF-06, RF-11 | Abrir WebSocket, obter posse e enviar avanço com distância simulada de 30 cm. | **Aprovado:** PWM positivo e telemetria coerente. |
| T-05 | RF-08, RF-09, RF-10 | Repetir integração com distância simulada de 8 cm. | **Aprovado:** avanço e pivô zerados. |
| T-06 | RF-08, RF-10 | Enviar marcha à ré com bloqueio ativo. | **Aprovado:** pelo menos uma roda em ré e nenhuma roda em avanço. |
| T-07 | RF-12 | Enviar mensagem `stop` durante a conexão. | **Aprovado:** fonte desativada e PWM das duas rodas igual a zero. |
| T-08 | RF-03 | Conectar dois clientes e solicitar posse simultânea. | **Aprovado:** segundo cliente recebeu `controlDenied`. |
| T-09 | RF-13 | Interromper o envio após comando válido e aguardar o watchdog. | **Aprovado:** parada automática e revogação em aproximadamente 600 ms. |
| T-10 | RNF-02 | Medir tempo do envio do comando até sua observação na telemetria, em loopback e simulação. | **Aprovado no ambiente de software:** mínimo 66,8 ms, mediana 99,9 ms e máximo 100,4 ms. |
| T-11 | RF-07, RNF-11 | Ligar HC-SR04 real, aproximar objeto plano e comparar a leitura com referência. | **Pendente de evidência física no material fornecido.** |
| T-12 | RF-04, RNF-04, RNF-09 | Abrir interface por HTTPS em celular, permitir sensores, calibrar e dirigir. | **Pendente de registro reproduzível no material fornecido.** |
| T-13 | RF-06, RNF-05 | Testar motores suspensos, sentidos, inversões e parada no hardware. | **Pendente de evidência física no material fornecido.** |

## 8.2 Resultados dos testes automatizados

A compilação limpa produziu os executáveis `raspberry_car` e `controller_safety_test`. O CTest apresentou:

```text
100% tests passed, 0 tests failed out of 1
```

No cenário de caminho livre, utilizando `--mock-distance-cm 30`, o teste de integração validou servidor, página, WebSocket, controle, telemetria e parada:

```text
Health, web app, WebSocket normal control, telemetry, and stop: PASS
```

No cenário de obstáculo, utilizando `--mock-distance-cm 8 --expect-blocked`, foram validados bloqueio do avanço e comportamento somente ré:

```text
Health, web app, WebSocket blocked/reverse-only control, telemetry, and stop: PASS
```

Um teste complementar confirmou posse exclusiva, watchdog e tempo de propagação até a telemetria:

```text
Exclusive ownership denial: PASS
Watchdog 600 ms stop: PASS
Command-to-telemetry loopback ms: min=66.8, median=99.9, max=100.4
```

A medição de latência foi realizada em loopback, com driver e distância simulados. Ela valida a temporização do software, mas não substitui a medição fim a fim no veículo, que inclui Wi-Fi, navegador, Raspberry Pi, PWM, ponte H, motores e dinâmica mecânica.

## 8.3 Procedimento de teste físico recomendado

Para concluir a evidência de campo, recomenda-se registrar fotografias, vídeos curtos e tabelas com os seguintes ensaios:

1. iniciar o backend sem `--gpio` e conferir `/health` por HTTP local;
2. iniciar o Caddy, abrir a interface por HTTPS e confirmar WSS conectado;
3. habilitar sensores, calibrar e verificar valores de inclinação e giroscópio;
4. suspender as rodas, limitar a velocidade e conferir os dois sentidos de cada motor;
5. executar o HC-SR04 sem motores e comparar 5, 10, 20 e 50 cm com uma régua;
6. ativar o conjunto completo e aproximar um obstáculo plano em baixa velocidade;
7. confirmar parada a 10 cm, bloqueio do pivô, disponibilidade da ré e liberação em 12 cm;
8. desligar a rede ou fechar a página e verificar a atuação do watchdog;
9. medir a latência fim a fim com vídeo em alta taxa de quadros ou instrumentação elétrica.

## 8.4 Limitações identificadas

A principal limitação é que a distância de 10 cm corresponde ao ponto de atuação lógica, não necessariamente à distância física final. Inércia, velocidade, aderência, atraso do sensor e frenagem do conjunto podem fazer o veículo percorrer distância adicional. Para os primeiros ensaios físicos, é recomendado configurar 20 cm para parada e 23 cm para liberação.

O projeto depende de certificado confiável no celular para que o HTTPS seja tratado como contexto seguro. Quando o endereço IP muda, certificados emitidos especificamente para o IP podem precisar ser regenerados. O uso de hostname local estável ou reserva DHCP reduz esse problema.

A versão final não configura automaticamente a Raspberry Pi como ponto de acesso. A operação foi documentada para rede Wi-Fi existente ou hotspot fornecido pelo celular. A criação automática de um ponto de acesso permanece como possível evolução.

# 9. Conclusões

O projeto atingiu o objetivo de integrar interface Web móvel, comunicação WebSocket, controle diferencial de motores e prevenção frontal de colisões em uma aplicação única executada na Raspberry Pi. A versão final eliminou caminhos legados de UDP, teclado e TUI, concentrando a interação remota em um protocolo persistente, monitorável e compatível com navegadores.

Os objetivos específicos relacionados a hospedagem da interface, posse exclusiva, joystick, controle por movimento, telemetria, watchdog, simulação, sensor e intertravamento foram implementados no código. Os testes automatizados confirmaram as propriedades mais críticas da lógica: parada a 10 cm, histerese até 12 cm, proibição de pivô, ré segura, fail-safe para leitura inválida, exclusividade de cliente, parada de emergência e interrupção por watchdog.

Os requisitos funcionais de software foram satisfeitos. Os requisitos não funcionais de modularidade, compilação, observabilidade, contexto seguro e inicialização segura também foram atendidos. A meta de resposta inferior a 200 ms foi observada no ambiente de simulação local, mas deve ser confirmada na montagem física. Da mesma forma, os testes de precisão do HC-SR04, direção dos motores e condução pelo giroscópio precisam ser acompanhados de evidências do protótipo para encerrar a validação completa do sistema eletromecânico.

Entre as principais dificuldades estiveram o acesso confiável ao servidor na rede local, a exigência de HTTPS para os sensores do navegador, o tratamento de permissão em dispositivos móveis, a sincronização entre threads, a geração de PWM em software e a necessidade de impedir qualquer avanço durante falhas do sensor. Essas dificuldades levaram a decisões importantes: endpoint de saúde, detecção automática da pasta Web, fallback de GPIO, Caddy como proxy TLS, watchdog curto, histerese e controle conservador em modo somente ré.

Como lições aprendidas, destacam-se a importância de testar software e hardware separadamente, manter uma fonte simulada de dados, tratar comunicação como recurso que pode falhar e incorporar segurança antes da atuação física. Também se mostrou útil separar comando solicitado, comando corrigido e comando efetivamente aplicado às rodas, pois essa distinção torna a telemetria e a depuração mais transparentes.

Como trabalhos futuros, recomenda-se implementar ponto de acesso gerenciado pela própria Raspberry Pi, registrar testes físicos automatizados, incorporar sensor lateral ou traseiro, medir velocidade das rodas com encoders, aplicar frenagem proporcional à distância e adotar certificado local associado a hostname estável. Outra evolução possível é substituir o limiar fixo por distância de parada adaptativa, calculada a partir da velocidade estimada do veículo.

# Referências

CADDY. **Automatic HTTPS**. [S. l.], [2026]. Disponível em: <https://caddyserver.com/docs/automatic-https>. Acesso em: 23 ago. 2026.

CADDY. **reverse_proxy (Caddyfile directive)**. [S. l.], [2026]. Disponível em: <https://caddyserver.com/docs/caddyfile/directives/reverse_proxy>. Acesso em: 23 ago. 2026.

FETTE, Ian; MELNIKOV, Alexey. **The WebSocket Protocol**. RFC 6455. Internet Engineering Task Force, 2011. Disponível em: <https://datatracker.ietf.org/doc/html/rfc6455>. Acesso em: 23 ago. 2026.

MDN WEB DOCS. **DeviceMotionEvent**. [S. l.], 2026. Disponível em: <https://developer.mozilla.org/en-US/docs/Web/API/DeviceMotionEvent>. Acesso em: 23 ago. 2026.

MDN WEB DOCS. **DeviceOrientationEvent: requestPermission() static method**. [S. l.], 2026. Disponível em: <https://developer.mozilla.org/en-US/docs/Web/API/DeviceOrientationEvent/requestPermission_static>. Acesso em: 23 ago. 2026.

RASPBERRY PI LTD. **Raspberry Pi computer hardware: GPIO and voltage specifications**. Cambridge, [2026]. Disponível em: <https://www.raspberrypi.com/documentation/computers/raspberry-pi.html>. Acesso em: 23 ago. 2026.

GRUPO C. **Código-fonte e documentação do Veículo Operado Remotamente com Sistema Anticolisão**. Projeto da disciplina PCS3732 - Laboratório de Processadores. São Paulo, 2026.
