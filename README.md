<div align="center">

### PCS3732 — Laboratório de Processadores

# Veículo Operado Remotamente com Sistema Anticolisão

**Grupo C**

</div>

## Integrantes

| Nome | Nº USP |
|---|---:|
| Paulo Emanuel Castagnaro | 11261934 |
| Thomaz Stecca Coelho | 13681634 |
| Wesley Oliveira Cunha | 14612367 |

---

## 1. Descrição do projeto

Este projeto implementa um veículo operado remotamente por uma interface Web acessada no navegador de um smartphone. A Raspberry Pi atua simultaneamente como servidor da aplicação, unidade de processamento e controlador do hardware do carrinho.

O sistema:

- hospeda a interface Web usada pelo celular;
- recebe comandos exclusivamente por WebSocket;
- usa o acelerômetro e o giroscópio do celular para gerar aceleração e direção;
- oferece joystick virtual como alternativa;
- aciona dois motores DC por uma ponte H;
- mede continuamente a distância frontal com um sensor HC-SR04;
- interrompe o movimento para frente quando um obstáculo alcança 10 cm;
- mantém somente a marcha à ré disponível durante o bloqueio frontal;
- para os motores quando os comandos WebSocket deixam de chegar por aproximadamente 600 ms;
- disponibiliza parada de emergência e telemetria na interface.

Não há transporte UDP, controle por teclado ou TUI. A comunicação de controle e telemetria é realizada exclusivamente por WebSocket. A página é servida por HTTPS por meio do Caddy, requisito necessário para que navegadores móveis disponibilizem as APIs de movimento em um contexto seguro.

A Raspberry Pi e o celular devem estar na mesma rede local. Essa rede pode ser um roteador Wi-Fi, um hotspot fornecido pelo celular ou, como evolução de infraestrutura, um ponto de acesso configurado na própria Raspberry Pi. A criação do ponto de acesso não é realizada automaticamente pelo executável do carrinho.

---

## 2. Objetivos

### 2.1 Objetivo geral

Desenvolver um veículo controlado remotamente por smartphone, com comunicação WebSocket, controle por movimento e mecanismo de prevenção de colisão baseado em sensor ultrassônico.

### 2.2 Objetivos específicos

- hospedar a aplicação de controle na Raspberry Pi;
- controlar aceleração e direção pelos sensores de movimento do celular;
- oferecer um joystick virtual para controle alternativo;
- acionar dois motores DC por controle diferencial;
- medir a distância frontal com o HC-SR04;
- impedir o avanço quando houver obstáculo a 10 cm ou menos;
- manter a marcha à ré disponível para permitir o afastamento do obstáculo;
- implementar watchdog e parada de emergência;
- usar HTTPS e WSS para acesso seguro à interface e aos sensores do celular;
- documentar e validar o sistema por testes automatizados e testes no hardware real.

---

## 3. Funcionamento geral

O celular acessa a interface hospedada pela Raspberry Pi. O Caddy recebe a conexão HTTPS/WSS na porta `443` e a encaminha para o backend C++ em `127.0.0.1:8080`. O backend interpreta os comandos de aceleração e direção, aplica as regras de segurança e controla a ponte H.

Simultaneamente, o HC-SR04 mede a distância frontal. Quando a leitura alcança 10 cm ou menos, o controlador interrompe qualquer movimento para frente. O bloqueio somente é liberado quando a distância chega a 12 cm ou mais, criando uma histerese que evita oscilações próximas ao limite.

```text
Smartphone
    │
    │ HTTPS + WSS
    ▼
Caddy :443
    │
    │ HTTP + WebSocket local
    ▼
raspberry_car :8080
    ├── Controle diferencial ──► Ponte H ──► Motores DC
    ├── HC-SR04 ───────────────► Intertravamento anticolisão
    └── Telemetria ────────────► Interface Web
```

---

## 4. Requisitos funcionais

| ID | Requisito funcional |
|---|---|
| RF-01 | O sistema deve permitir controlar o veículo pelo navegador de um smartphone. |
| RF-02 | O sistema deve receber aceleração e direção a partir do acelerômetro e do giroscópio do celular. |
| RF-03 | A interface deve oferecer joystick virtual como alternativa aos sensores de movimento. |
| RF-04 | A Raspberry Pi deve acionar os motores DC por meio de uma ponte H. |
| RF-05 | O sistema deve medir continuamente a distância frontal com o HC-SR04. |
| RF-06 | O veículo deve interromper o avanço quando a distância for igual ou inferior a 10 cm. |
| RF-07 | Durante o bloqueio frontal, somente movimentos de marcha à ré devem ser permitidos. |
| RF-08 | O avanço deve ser liberado novamente somente quando a distância for igual ou superior a 12 cm. |
| RF-09 | Os motores devem parar quando comandos válidos deixarem de chegar durante o período do watchdog. |
| RF-10 | A interface deve exibir conexão, distância, bloqueio frontal e comandos dos motores. |
| RF-11 | A interface deve disponibilizar uma parada de emergência. |

---

## 5. Requisitos não funcionais

| ID | Requisito não funcional |
|---|---|
| RNF-01 | A comunicação de controle e telemetria deve utilizar WebSocket, sem UDP. |
| RNF-02 | A interface deve ser acessada por HTTPS e o WebSocket por WSS para habilitar as APIs de movimento do navegador. |
| RNF-03 | O sistema deve iniciar com os motores parados. |
| RNF-04 | O watchdog deve interromper os motores após aproximadamente 600 ms sem comando válido. |
| RNF-05 | A resposta entre comando e acionamento deve ter como meta latência inferior a 200 ms na rede local. |
| RNF-06 | Falhas ou leituras inválidas do HC-SR04, quando o sensor estiver habilitado, devem resultar em estado seguro com avanço bloqueado. |
| RNF-07 | A Raspberry Pi e os motores devem utilizar alimentação adequada; recomenda-se separar a alimentação de potência dos motores da alimentação lógica da Raspberry Pi e manter GND comum. |
| RNF-08 | A interface deve ser responsiva e utilizável em smartphones. |
| RNF-09 | O backend deve expor um endpoint `/health` para diagnóstico. |
| RNF-10 | O código deve ser compilável com CMake e C++17. |

---

## 6. Componentes e ferramentas

### 6.1 Hardware

| Componente | Função |
|---|---|
| Raspberry Pi | Executar o sistema operacional, o servidor WebSocket e a lógica de controle |
| Smartphone | Exibir a interface e fornecer acelerômetro e giroscópio |
| Dois motores DC com rodas | Movimentar o veículo |
| Ponte H | Controlar velocidade e sentido dos motores |
| Sensor HC-SR04 | Medir a distância frontal |
| Resistores para divisor de tensão | Reduzir o ECHO do HC-SR04 de aproximadamente 5 V para nível seguro de 3,3 V |
| Chassi | Sustentar os componentes |
| Fonte de 5 V adequada | Alimentar a Raspberry Pi |
| Bateria/fonte dos motores | Alimentar os motores sem sobrecarregar a Raspberry Pi |

### 6.2 Software

| Ferramenta | Uso |
|---|---|
| C++17 | Backend, WebSocket, GPIO, controle e leitura do HC-SR04 |
| HTML, CSS e JavaScript | Interface Web do smartphone |
| CMake | Configuração e compilação |
| CTest | Execução dos testes C++ |
| Python 3 | Teste de integração WebSocket |
| Caddy | Terminação HTTPS/WSS e proxy reverso |
| systemd | Inicialização automática do backend e do Caddy |
| Git/GitHub | Versionamento e entrega do código-fonte |

---

## 7. Organização do repositório

A estrutura final recomendada para o repositório é:

```text
projeto/
├── docs/
│   ├── relatorio.md
│   ├── diagramas/
│   │   ├── fontes-editaveis/
│   │   └── exportados/
│   ├── figuras/
│   ├── evidencias/
│   ├── HC_SR04.md
│   ├── PHONE_SENSOR_CONTROL.md
│   ├── RASPBERRY_PI_GPIO_BLUEPRINT.md
│   └── WEBSOCKET_PROTOCOL.md
├── include/
│   ├── controller.hpp
│   ├── hardware.hpp
│   ├── types.hpp
│   ├── ultrasonic_sensor.hpp
│   └── web_control_server.hpp
├── src/
│   ├── controller.cpp
│   ├── hardware.cpp
│   ├── main.cpp
│   ├── ultrasonic_sensor.cpp
│   └── web_control_server.cpp
├── web/
│   ├── app.js
│   ├── index.html
│   ├── styles.css
│   ├── favicon.svg
│   └── manifest.webmanifest
├── tests/
│   ├── test_controller.cpp
│   └── test_websocket.py
├── deploy/
│   ├── install_service.sh
│   └── uninstall_service.sh
├── Caddyfile
├── CMakeLists.txt
├── build_raspberry.sh
├── CHANGELOG.md
├── README.md
├── LICENSE
└── .gitignore
```

Função das principais pastas:

- `docs/`: relatório, diagramas, figuras, especificações e evidências dos testes;
- `include/`: cabeçalhos C++ e interfaces dos módulos;
- `src/`: implementação do backend e do controle do hardware;
- `web/`: aplicação executada no navegador do celular;
- `tests/`: testes automatizados e de integração;
- `deploy/`: scripts para instalar ou remover os serviços da Raspberry Pi;
- `build/`: arquivos gerados pelo CMake; não deve ser versionada.

Se `docs/relatorio.md`, `docs/diagramas/`, `docs/figuras/`, `docs/evidencias/` ou `LICENSE` ainda não existirem, eles devem ser criados antes da entrega final para atender à organização solicitada.

---

## 8. Arquitetura do sistema

```text
Celular
  │
  │ HTTPS + WSS
  ▼
Caddy :443
  │
  │ HTTP + WebSocket local
  ▼
raspberry_car :8080
  ├── Interface Web
  ├── WebSocket /ws
  ├── Controle diferencial dos motores
  ├── GPIO da ponte H
  └── HC-SR04
```

O executável C++ continua ouvindo em `127.0.0.1:8080`. O Caddy fica exposto na porta HTTPS `443` e encaminha tanto as requisições HTTP quanto a conexão WebSocket para o executável.

O Caddy é necessário para o controle por movimento porque `DeviceOrientationEvent` e `DeviceMotionEvent` são APIs restritas a **contextos seguros**. Ao acessar a Raspberry Pi por um endereço de rede comum, como `192.168.x.x`, isso significa usar HTTPS. O projeto seleciona automaticamente `wss://` quando a página é aberta por `https://`.

---

## 9. Requisitos de hardware e software

Esta seção apresenta os requisitos necessários para instalar e executar o protótipo.

### Hardware

- Raspberry Pi com Raspberry Pi OS;
- cartão microSD e fonte adequada;
- celular com navegador moderno e sensores de movimento;
- ponte H compatível com os motores;
- dois motores DC;
- sensor ultrassônico HC-SR04;
- resistores para o divisor de tensão do pino ECHO;
- bateria/fonte dos motores adequada;
- conexão Wi-Fi ou hotspot entre o celular e a Raspberry Pi.

### Software

- compilador C++ com suporte a C++17;
- CMake;
- Caddy;
- systemd, disponível normalmente no Raspberry Pi OS.

---

## 10. Mapeamento GPIO

Todos os números abaixo usam a numeração **BCM**, e não a numeração física do conector.

### Ponte H

| Sinal | GPIO BCM | Pino físico | Função |
|---|---:|---:|---|
| ENA | 16 | 36 | PWM do motor esquerdo |
| IN1 | 20 | 38 | Direção do motor esquerdo |
| IN2 | 21 | 40 | Direção do motor esquerdo |
| IN3 | 26 | 37 | Direção do motor direito |
| IN4 | 19 | 35 | Direção do motor direito |
| ENB | 13 | 33 | PWM do motor direito |

Os valores padrão estão definidos em `include/hardware.hpp`.

### HC-SR04

| HC-SR04 | Raspberry Pi | Pino físico |
|---|---|---:|
| VCC | 5 V | 2 ou 4 |
| GND | GND | 6, 9, 14, 20, 25, 30, 34 ou 39 |
| TRIG | GPIO 23 | 16 |
| ECHO | GPIO 24 por divisor de tensão | 18 |

Os valores padrão estão definidos em `include/ultrasonic_sensor.hpp` e também podem ser substituídos na linha de comando por `--trig-pin` e `--echo-pin`.

### Divisor de tensão obrigatório para o ECHO

O ECHO do HC-SR04 trabalha próximo de 5 V, enquanto a entrada GPIO da Raspberry Pi trabalha em 3,3 V. **Não conecte ECHO diretamente à GPIO.**

Exemplo de divisor:

```text
HC-SR04 ECHO ---- 1 kΩ ----+---- GPIO 24
                           |
                         2 kΩ
                           |
                          GND
```

A Raspberry Pi, o HC-SR04 e a lógica da ponte H devem compartilhar o mesmo GND.

---

## 11. Preparar a Raspberry Pi

Conecte a Raspberry Pi à mesma rede do celular. O celular também pode fornecer um hotspot e a Raspberry Pi pode se conectar a ele.

Atualize os índices e instale as ferramentas de compilação:

```bash
sudo apt update
sudo apt install -y build-essential cmake curl unzip python3
```

## 12. Extrair e compilar o projeto

Supondo que o ZIP esteja em `~/Downloads`:

```bash
cd ~/Downloads
unzip raspberry_car_hcsr04_websocket.zip
cd raspberry_car_sim
```

Compile:

```bash
cmake -S . -B build
cmake --build build -j2
```

Execute os testes:

```bash
ctest --test-dir build --output-on-failure
```

O executável será criado em:

```text
build/raspberry_car
```

## 13. Como executar o projeto depois da compilação

Depois que o comando abaixo terminar sem erros:

```bash
cmake --build build -j2
```

o programa compilado estará em:

```text
build/raspberry_car
```

Confirme que o executável existe:

```bash
ls -l build/raspberry_car
```

Todos os comandos desta seção devem ser executados a partir da pasta raiz do projeto, por exemplo:

```bash
cd ~/Downloads/raspberry_car_sim
```

Ajuste o caminho caso o projeto esteja em outro diretório.

### 13.1 Executar apenas o servidor, sem motores e sem HC-SR04

Este é o primeiro teste recomendado. Ele inicia a interface Web e o WebSocket em modo de simulação, sem acionar GPIOs:

```bash
./build/raspberry_car \
  --bind 127.0.0.1 \
  --port 8080
```

O processo permanece ativo no terminal. Para encerrá-lo, pressione:

```text
Ctrl+C
```

Enquanto ele estiver em execução, abra outro terminal na Raspberry Pi e verifique o endpoint de saúde:

```bash
curl http://127.0.0.1:8080/health
```

### 13.2 Executar somente com o HC-SR04

Depois de conferir a ligação elétrica e o divisor de tensão do ECHO, execute:

```bash
./build/raspberry_car \
  --ultrasonic \
  --trig-pin 23 \
  --echo-pin 24 \
  --stop-distance-cm 10 \
  --release-distance-cm 12 \
  --bind 127.0.0.1 \
  --port 8080
```

Nesse modo, o sensor é lido e a telemetria é enviada pelo WebSocket, mas os motores não são acionados porque `--gpio` não foi informado.

### 13.3 Executar o carrinho completo

Depois de validar separadamente o servidor e o sensor, execute o sistema completo:

```bash
./build/raspberry_car \
  --gpio \
  --ultrasonic \
  --trig-pin 23 \
  --echo-pin 24 \
  --stop-distance-cm 10 \
  --release-distance-cm 12 \
  --bind 127.0.0.1 \
  --port 8080
```

Esse comando:

- ativa a ponte H e os motores com `--gpio`;
- ativa o HC-SR04 com `--ultrasonic`;
- usa GPIO 23 para TRIG e GPIO 24 para ECHO;
- bloqueia o avanço a 10 cm;
- libera novamente o avanço a partir de 12 cm;
- mantém o backend acessível apenas localmente em `127.0.0.1:8080`, para que o Caddy seja o único ponto exposto à rede.

No primeiro teste com motores, mantenha as rodas suspensas do chão.

### 13.4 Executar junto com o Caddy

Para o controle pelo giroscópio do celular, o navegador deve abrir a aplicação por HTTPS. Depois de instalar e configurar o Caddy conforme as seções seguintes, precisam existir dois processos ativos:

#### Terminal 1 — programa do carrinho

```bash
cd ~/Downloads/raspberry_car_sim

./build/raspberry_car \
  --gpio \
  --ultrasonic \
  --trig-pin 23 \
  --echo-pin 24 \
  --stop-distance-cm 10 \
  --release-distance-cm 12 \
  --bind 127.0.0.1 \
  --port 8080
```

#### Terminal 2 — Caddy em primeiro plano

Se o `Caddyfile` estiver na raiz do projeto:

```bash
cd ~/Downloads/raspberry_car_sim
sudo caddy run --config ./Caddyfile
```

Como alternativa, se o Caddy já estiver configurado como serviço:

```bash
sudo systemctl restart caddy
sudo systemctl status caddy
```

Com os dois processos ativos, abra no celular:

```text
https://raspberrypi.local/
```

Se o Caddyfile estiver configurado com o endereço IP da Raspberry Pi, abra:

```text
https://<IP_DA_RASPBERRY>/
```

Não use `:8080` no endereço do celular. A porta `8080` é interna, entre o Caddy e o programa C++.

O fluxo de execução é:

```text
Celular
   │
   │ HTTPS + WSS, porta 443
   ▼
Caddy
   │
   │ HTTP + WebSocket local
   ▼
raspberry_car, 127.0.0.1:8080
   ├── ponte H e motores
   └── HC-SR04
```

### 13.5 Verificar se os processos estão ativos

Teste diretamente o backend:

```bash
curl http://127.0.0.1:8080/health
```

Teste por meio do Caddy:

```bash
curl -k https://raspberrypi.local/health
```

Confira as portas abertas:

```bash
sudo ss -ltnp | grep -E ':443|:8080'
```

O resultado esperado é equivalente a:

```text
127.0.0.1:8080   raspberry_car
0.0.0.0:443      caddy
```

Quando os serviços `raspberry-car` e `caddy` forem configurados nas seções seguintes, não será necessário manter terminais abertos. O systemd iniciará os processos automaticamente.

---

## 14. Testar o servidor sem motores e sem sensor

Inicie o backend apenas na interface local:

```bash
./build/raspberry_car \
  --bind 127.0.0.1 \
  --port 8080
```

Em outro terminal da Raspberry Pi:

```bash
curl http://127.0.0.1:8080/health
```

Resposta esperada:

```json
{
  "status": "ok",
  "transport": "websocket",
  "bind": "127.0.0.1",
  "port": 8080,
  "websocketPath": "/ws"
}
```

Pressione `Ctrl+C` para encerrar.

---

## 15. Testar a lógica de obstáculo sem HC-SR04

Simule um obstáculo a 8 cm:

```bash
./build/raspberry_car \
  --mock-distance-cm 8 \
  --bind 127.0.0.1 \
  --port 8080
```

O estado esperado é:

```text
FORWARD BLOCKED — REVERSE ONLY
```

Nesse estado:

- comando para frente resulta em parada;
- comando de giro parado resulta em parada;
- marcha à ré continua disponível;
- nenhuma roda pode receber comando positivo.

Simule caminho livre:

```bash
./build/raspberry_car \
  --mock-distance-cm 30 \
  --bind 127.0.0.1 \
  --port 8080
```

---

## 16. Testar o HC-SR04 sem acionar os motores

Depois de conferir a fiação e o divisor de tensão:

```bash
./build/raspberry_car \
  --ultrasonic \
  --trig-pin 23 \
  --echo-pin 24 \
  --stop-distance-cm 10 \
  --release-distance-cm 12 \
  --bind 127.0.0.1 \
  --port 8080
```

A distância será registrada no terminal e enviada pela telemetria WebSocket.

O bloqueio é ativado em `10 cm` ou menos e liberado apenas em `12 cm` ou mais. A diferença de 2 cm é uma histerese que evita a alternância rápida quando a leitura oscila próxima do limite.

Pressione `Ctrl+C` para encerrar o teste.

---

## 17. Instalar o Caddy

O pacote oficial para Debian, Ubuntu e Raspbian pode ser instalado assim:

```bash
sudo apt install -y debian-keyring debian-archive-keyring apt-transport-https curl

curl -1sLf 'https://dl.cloudsmith.io/public/caddy/stable/gpg.key' \
  | sudo gpg --dearmor \
  -o /usr/share/keyrings/caddy-stable-archive-keyring.gpg

curl -1sLf 'https://dl.cloudsmith.io/public/caddy/stable/debian.deb.txt' \
  | sudo tee /etc/apt/sources.list.d/caddy-stable.list

sudo chmod o+r /usr/share/keyrings/caddy-stable-archive-keyring.gpg
sudo chmod o+r /etc/apt/sources.list.d/caddy-stable.list

sudo apt update
sudo apt install -y caddy
```

Confirme:

```bash
caddy version
systemctl status caddy
```

---

## 18. Configurar o Caddyfile

O projeto inclui um arquivo `Caddyfile` de exemplo:

```caddyfile
https://raspberrypi.local {
    tls internal
    reverse_proxy 127.0.0.1:8080
}
```

Copie-o para o local usado pelo serviço:

```bash
sudo cp Caddyfile /etc/caddy/Caddyfile
```

### O que cada linha faz

```caddyfile
https://raspberrypi.local
```

Define o endereço HTTPS usado pelo celular. Quando `raspberrypi.local` não for resolvido pela rede/hotspot, substitua-o pelo IP retornado por `hostname -I`, por exemplo:

```caddyfile
https://192.168.43.120 {
    tls internal
    reverse_proxy 127.0.0.1:8080
}
```

```caddyfile
tls internal
```

Faz o Caddy emitir o certificado com sua autoridade certificadora local. Esse modo é adequado para uma rede local sem domínio público, mas o certificado raiz do Caddy precisa ser instalado e considerado confiável no celular.

```caddyfile
reverse_proxy 127.0.0.1:8080
```

Encaminha para o programa C++:

- a página Web;
- `/health`;
- a atualização para WebSocket em `/ws`;
- os comandos e a telemetria WebSocket.

Não é necessário criar uma regra separada para `/ws`; o `reverse_proxy` do Caddy encaminha a atualização de protocolo usada pelo WebSocket.

### Validar e carregar a configuração

```bash
sudo caddy fmt --overwrite /etc/caddy/Caddyfile
sudo caddy validate --config /etc/caddy/Caddyfile
sudo systemctl reload caddy
```

Confira os logs:

```bash
journalctl -u caddy -n 100 --no-pager
```

---

## 19. Confiar no certificado local do Caddy

O HTTPS somente será reconhecido como seguro no celular depois que o certificado raiz local for instalado.

Depois de iniciar o Caddy pela primeira vez, o certificado raiz costuma estar em:

```text
/var/lib/caddy/.local/share/caddy/pki/authorities/local/root.crt
```

Instale também a confiança na própria Raspberry Pi:

```bash
sudo caddy trust
```

Copie somente o certificado público para a pasta do usuário:

```bash
sudo cp \
  /var/lib/caddy/.local/share/caddy/pki/authorities/local/root.crt \
  "$HOME/caddy-root.crt"

sudo chown "$USER":"$(id -gn)" "$HOME/caddy-root.crt"
```

**Não copie nem compartilhe a chave privada da autoridade certificadora.**

### Transferir o certificado para o celular

Uma opção simples é servir temporariamente a pasta pessoal:

```bash
cd "$HOME"
python3 -m http.server 8000
```

No celular, abra:

```text
http://<IP_DA_RASPBERRY>:8000/caddy-root.crt
```

Depois de baixar o arquivo, encerre o servidor temporário com `Ctrl+C`.

### Android

O caminho varia conforme o fabricante, mas normalmente é semelhante a:

```text
Configurações
→ Segurança ou Segurança e privacidade
→ Criptografia e credenciais
→ Instalar certificado
→ Certificado de CA
```

Selecione `caddy-root.crt` e confirme. Alguns navegadores mantêm um repositório próprio de certificados; nesses casos, o certificado também pode precisar ser importado no próprio navegador.

### iPhone/iPad

1. Abra o arquivo `caddy-root.crt` no aparelho e aceite instalar o perfil.
2. Acesse `Ajustes → Geral → VPN e Gerenciamento de Dispositivo` e conclua a instalação.
3. Acesse `Ajustes → Geral → Sobre → Ajustes de Confiança do Certificado`.
4. Ative a confiança total para a autoridade do Caddy.

Instale o certificado apenas em aparelhos autorizados a controlar o carrinho.

---

## 20. Criar o serviço do carrinho

Entre na pasta do projeto compilado:

```bash
cd ~/Downloads/raspberry_car_sim
```

Ajuste o caminho caso o projeto esteja em outro diretório.

Crie o serviço usando o usuário atual e o caminho absoluto atual:

```bash
PROJECT_DIR="$(pwd)"
SERVICE_USER="$USER"
SERVICE_GROUP="$(id -gn)"

sudo tee /etc/systemd/system/raspberry-car.service > /dev/null <<SERVICE
[Unit]
Description=Raspberry Pi WebSocket RC Car
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=$SERVICE_USER
Group=$SERVICE_GROUP
SupplementaryGroups=gpio
WorkingDirectory=$PROJECT_DIR
ExecStart=$PROJECT_DIR/build/raspberry_car --gpio --ultrasonic --trig-pin 23 --echo-pin 24 --stop-distance-cm 10 --release-distance-cm 12 --bind 127.0.0.1 --port 8080 --web-root $PROJECT_DIR/web
Restart=on-failure
RestartSec=2
NoNewPrivileges=true

[Install]
WantedBy=multi-user.target
SERVICE
```

Ative o serviço:

```bash
sudo systemctl daemon-reload
sudo systemctl enable --now raspberry-car
```

Confira:

```bash
systemctl status raspberry-car
journalctl -u raspberry-car -n 100 --no-pager
```

Verifique se o backend está ouvindo apenas localmente:

```bash
ss -ltnp | grep ':8080'
```

Resultado esperado:

```text
127.0.0.1:8080
```

O celular não acessa diretamente a porta `8080`; ele acessa o Caddy por HTTPS na porta `443`.

---

## 21. Acessar pelo celular

Com o celular e a Raspberry Pi na mesma rede, abra:

```text
https://raspberrypi.local/
```

Ou, caso tenha configurado o IP no Caddyfile:

```text
https://<IP_DA_RASPBERRY>/
```

Não acrescente `:8080`. O Caddy usa a porta HTTPS padrão `443`.

Na interface:

1. confirme que o WebSocket aparece como conectado;
2. teste primeiro o joystick virtual;
3. selecione o modo de inclinação/movimento;
4. toque em **Enable sensors** ou no botão equivalente;
5. conceda a permissão solicitada pelo navegador;
6. mantenha o celular na posição normal de condução;
7. faça a calibração do ponto neutro;
8. arme o controle;
9. incline para frente/trás e para os lados;
10. use o botão de emergência sempre que necessário.

Em navegadores que implementam `requestPermission()`, a permissão dos sensores precisa ser solicitada a partir de um toque do usuário. Por isso o botão de habilitação deve ser pressionado manualmente.

---

## 22. Estratégia de validação e testes

A validação combina testes automatizados, testes de integração e verificações manuais no hardware real. Os testes automatizados disponíveis no repositório são:

- `tests/test_controller.cpp`: valida a lógica de controle diferencial, o bloqueio frontal e a permissão de marcha à ré;
- `tests/test_websocket.py`: valida o endpoint de saúde, a interface Web, a abertura do WebSocket, o envio de comandos, a telemetria e a parada de emergência.

Execute os testes C++ registrados no CMake com:

```bash
ctest --test-dir build --output-on-failure
```

Com o backend ativo em `127.0.0.1:8080`, execute também o teste de integração WebSocket:

```bash
python3 tests/test_websocket.py \
  --host 127.0.0.1 \
  --port 8080
```

## 23. Comandos úteis

### Estado dos serviços

```bash
systemctl status raspberry-car
systemctl status caddy
```

### Logs em tempo real

```bash
journalctl -u raspberry-car -f
```

```bash
journalctl -u caddy -f
```

### Testar o backend local

```bash
curl http://127.0.0.1:8080/health
```

### Testar pelo Caddy

Depois de instalar a confiança do certificado na Raspberry Pi:

```bash
curl https://raspberrypi.local/health
```

Ou com o IP configurado:

```bash
curl https://<IP_DA_RASPBERRY>/health
```

### Reiniciar tudo

```bash
sudo systemctl restart raspberry-car
sudo systemctl restart caddy
```

### Recarregar somente o Caddyfile

```bash
sudo caddy validate --config /etc/caddy/Caddyfile
sudo systemctl reload caddy
```

---

## 24. Metodologia de desenvolvimento e status

O desenvolvimento foi conduzido de forma incremental, separando a implementação em blocos verificáveis:

1. validação da Raspberry Pi e do acesso às GPIOs;
2. controle dos motores pela ponte H;
3. criação do servidor HTTP e WebSocket;
4. desenvolvimento da interface Web responsiva;
5. integração do acelerômetro e do giroscópio do celular;
6. implementação do joystick virtual;
7. leitura do HC-SR04;
8. implementação do bloqueio frontal e da histerese;
9. configuração de HTTPS/WSS com Caddy;
10. criação de testes automatizados e testes integrados no hardware.
