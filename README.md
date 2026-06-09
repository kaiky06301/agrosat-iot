# 🛰️ AgroSat — Protótipo IoT (ESP32)

**Global Solution FIAP 2026/1 · Disciplina: IoT / Disruptive Architectures**

Protótipo de **agricultura de precisão**: um ESP32 instalado no **talhão** mede o
solo e o ambiente, mostra as leituras num LCD, expõe uma **API REST por Wi-Fi**,
publica os dados via **MQTT** e aciona a **bomba de irrigação** automaticamente
quando o solo seca (com alerta de **LED + buzzer**).

ODS atendidas: **2** (Fome Zero), **8** (Trabalho/Crescimento), **9** (Indústria/Inovação), **13** (Ação Climática).

---

## 🔗 Links da entrega

| | |
|---|---|
| 🎥 **Vídeo demonstrativo (YouTube)** | https://youtu.be/TYSZDWEIqrI |
| 💻 **Repositório** | https://github.com/kaiky06301/agrosat-iot |
| 🧪 **Simulação** | Wokwi (ESP32) — importar `agrosat_esp32.ino` + `diagram.json` |

### 👥 Integrantes (Grupo 4 — Turma 2TDSR)
- RM 565733 — Erick Bernardes Bradaschia
- RM 564054 — Gabriel Santos Claudino
- RM 565060 — Jonathan Moreira Gomes
- RM 566067 — Kaiky de Oliveira Silva
- RM 559523 — Lucas Fortes de Lima

---

## 📦 Arquivos

| Arquivo | Descrição |
|---|---|
| `agrosat_esp32.ino` | Firmware Arduino/C++ completo (sensores, atuadores, LCD, Wi-Fi, REST, MQTT). |
| `diagram.json` | Circuito do Wokwi (ESP32 + sensores + atuadores + LCD). |
| `wokwi.toml` | Config opcional para simular pela extensão Wokwi do VS Code. |
| `libraries.txt` | Bibliotecas necessárias. |
| `dashboard.html` | Painel web que consome os endpoints REST (com modo mock). |
| `README.md` | Este guia. |

---

## 🔌 Circuito (pinos)

| Componente | Função | Pino ESP32 |
|---|---|---|
| Potenciômetro | **Umidade do solo** (entrada 1) | GPIO **34** (ADC) |
| LDR / fotorresistor | Luminosidade (campo do contrato) | GPIO **35** (ADC) |
| DHT22 | **Temperatura + umidade do ar** (entrada 2) | GPIO **15** |
| Módulo relé | **Bomba de irrigação** (saída 1) | GPIO **26** |
| LED vermelho (resistor 220Ω) | Alerta de seca (saída 2) | GPIO **2** |
| Buzzer | Alerta sonoro de seca | GPIO **27** |
| LCD I2C 16x2 (0x27) | Display | SDA **21** / SCL **22** |

> Os pinos do `diagram.json` batem exatamente com os `#define` do `.ino`.

---

## ▶️ Como simular no Wokwi

1. Acesse **https://wokwi.com** e faça login.
2. Clique em **New Project → ESP32**.
3. Na aba **`diagram.json`**, apague o conteúdo e **cole o nosso `diagram.json`**.
4. Na aba **`sketch.ino`**, apague tudo e **cole o `agrosat_esp32.ino`**.
5. Abra o **Library Manager** (ícone de biblioteca) e adicione as libs do
   `libraries.txt`:
   - `DHT sensor library`, `Adafruit Unified Sensor`, `LiquidCrystal_I2C`,
     `ArduinoJson`, `PubSubClient`.
6. Clique em **▶ Start the simulation**.
7. No Wokwi o Wi-Fi `Wokwi-GUEST` conecta sozinho; o **IP** aparece no LCD e no
   **Serial Monitor**.

### Testando os sensores na simulação
- Gire o **potenciômetro da umidade do solo**: ao cair **abaixo de 20%**, o LED
  acende, o buzzer apita, o LCD mostra **"!! ALERTA SECA !!"** e a **bomba liga**
  sozinha (modo AUTO).
- Clique no **DHT22** para ajustar temperatura/umidade do ar.

---

## 🌐 API REST (WebServer na porta 80)

JSON em **camelCase**, seguindo o contrato de domínio (`LeituraSensor`).

| Método | Rota | Descrição |
|---|---|---|
| `GET` | `/leitura` | Retorna `umidadeSolo`, `temperatura`, `umidadeAr`, `luminosidade`, `idSensor`, `dataHora`. |
| `GET` | `/status` | Estado: `wifi`, `mqtt`, `bombaLigada`, `modo`, `alertaSeca`, `limiarSeca`, `uptimeMs`. |
| `POST` | `/irrigar` | Liga a bomba (passa para modo **MANUAL**). |
| `GET` | `/irrigar/off` | Desliga a bomba. |
| `GET` | `/modo/auto` | Volta ao modo **AUTO** (bomba automática pela umidade). |

Exemplo de resposta de `GET /leitura`:
```json
{ "idSensor": 1, "umidadeSolo": 18, "temperatura": 27.4, "umidadeAr": 61, "luminosidade": 73, "dataHora": 123456 }
```

> ⚠️ No Wokwi o IP é interno do simulador e **não é acessível pelo navegador do PC**.
> Para testar o dashboard contra hardware real, grave o `.ino` num ESP32 físico e
> use o IP que aparecer no Serial Monitor.

---

## 📡 MQTT (opcional, já incluído)

- Broker: `broker.hivemq.com:1883`
- Tópico: **`agrosat/leitura`**
- Publica o mesmo JSON de `/leitura` a cada 5s.
- Para ver: use um cliente MQTT (ex.: HiveMQ Web Client) e assine `agrosat/leitura`.

---

## 🖥️ Dashboard web (`dashboard.html`)

1. Abra `dashboard.html` no navegador (duplo clique).
2. Sem ESP32 acessível ele já mostra **dados simulados (mock)** — bom para o vídeo.
3. Com ESP32 físico: coloque o **IP** no campo e clique **Conectar** (faz poll a cada 3s).
4. Botões: **Irrigar**, **Parar bomba** e **Modo AUTO**.

---

## ✅ O que o Kaiky precisa fazer

- [ ] Criar projeto ESP32 no **Wokwi** e colar `diagram.json` + `agrosat_esp32.ino`.
- [ ] Adicionar as bibliotecas do `libraries.txt` no Library Manager do Wokwi.
- [ ] Rodar a simulação e **conferir o LCD + Serial Monitor** mostrando as leituras.
- [ ] Demonstrar a regra de seca: girar o potenciômetro < 20% → LED/buzzer/bomba ligam.
- [ ] **Gravar o vídeo** mostrando: leituras no LCD, alerta de seca, bomba ligando e os endpoints REST (pode usar a aba de rede do Wokwi ou o dashboard com mock).
- [ ] Abrir o `dashboard.html` no vídeo mostrando o painel consumindo os dados.
- [ ] (Opcional) Assinar o tópico MQTT `agrosat/leitura` num cliente e mostrar as mensagens.
- [ ] Subir tudo no GitHub e registrar o link no Trello/entrega da FIAP.

---

### Requisitos da disciplina — checklist
- [x] **2 entradas**: potenciômetro (umidade do solo) + DHT22 (temp/umidade do ar).
- [x] **2 saídas**: relé (bomba) + LED/buzzer (alerta de seca).
- [x] **1 display**: LCD I2C 16x2.
- [x] **Wi-Fi** conectado.
- [x] **WebServer REST** com 5 endpoints (mínimo era 3).
- [x] **MQTT** publicando em `agrosat/leitura`.
- [x] **Lógica** de limiar de seca (< 20%) acionando alerta + irrigação.
