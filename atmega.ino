// Versão apos Fernanda
// Inicio Pesquisa 2025 - Victor Caua

#include <LiquidCrystal.h>
#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <DHT_U.h>

// ======== CONFIGURAÇÕES ========
#define DHTPIN 2
#define DHTTYPE DHT11
DHT_Unified dht(DHTPIN, DHTTYPE);
sensors_event_t event;

const int pin_RS = 8, pin_EN = 9, pin_d2 = 4, pin_d5 = 5, pin_d6 = 6, pin_d7 = 7, pin_BL = 10;
LiquidCrystal lcd(pin_RS, pin_EN, pin_d2, pin_d5, pin_d6, pin_d7);

#define sensorEntrada1 13
#define sensorEntrada2 12
#define sensorSaida1 11
#define sensorSaida2 3

int totalEntradasAcumuladas = 0;
int totalSaidasAcumuladas = 0;

const bool serialAtivada = true;

const int num_Menu = 7;
int col_[num_Menu] = { 0 }, lin_[num_Menu] = { 0 };
int menu_Atual = 0, tecla = -1, anterior_tecla = -1, modoOperacao = 0;

unsigned long previousMillisDisplay = 0;
const long intervalDisplay = 50;

unsigned long previousMillisVelocidade = 0;
const long intervalVelocidade = 500;

unsigned long previousMillisTempUmid = 0;
const long intervalTempUmid = 3000;

unsigned long ultimoTempoColeta = 0;
const unsigned long intervaloColeta = 20000;  // 1 minuto

int binariosMinutoEntrada[120], binariosMinutoSaida[120];
int totalBinariosEntrada = 0, totalBinariosSaida = 0;

int bufferEntradas[5], bufferSaidas[5];
int minutoAtual = 0;

int intervalCheck = 500;

// ======== SETUP ========
void setup() {
  dht.begin();
  sensor_t sensor;
  dht.temperature().getSensor(&sensor);
  dht.humidity().getSensor(&sensor);

  lcd.begin(16, 2);
  lcd.setCursor(1, 0);
  lcd.print("SISTEMA ATIVO");
  delay(3000);

  cria_Menu(menu_Atual, tecla);

  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(sensorEntrada1, INPUT);
  pinMode(sensorEntrada2, INPUT);
  pinMode(sensorSaida1, INPUT_PULLUP);
  pinMode(sensorSaida2, INPUT_PULLUP);

  if (serialAtivada) {
    Serial.begin(115200);
    Serial.println("Iniciado!");
  }
}

// ======== LOOP ========
void loop() {
  unsigned long currentMillis = millis();

  if (currentMillis - previousMillisDisplay >= intervalDisplay) {
    previousMillisDisplay = currentMillis;
    tecla = analogRead(0);

    if (tecla != anterior_tecla) {
      anterior_tecla = tecla;

      if (tecla > 60 && tecla <= 400) {
        menu_Atual = verifica_Menu(tecla, menu_Atual);
        atualiza_Menu(menu_Atual, tecla);
      }
    }
  }

  if (currentMillis - previousMillisVelocidade >= intervalVelocidade) {
    previousMillisVelocidade = currentMillis;
    atualiza_Velocidade_Sensor(tecla, menu_Atual);
    atualiza_Modo_Operacao(tecla, menu_Atual);
  }

  if (currentMillis - previousMillisTempUmid >= intervalTempUmid) {
    previousMillisTempUmid = currentMillis;

    if (menu_Atual == 3) exibe_Umidade(true);
    if (menu_Atual == 2) exibe_Temperatura(true);
  }

  if (menu_Atual == 5) {
    verifica_MudancaEstadoEntrada(currentMillis);
    verifica_MudancaEstadoSaida(currentMillis);

    if (currentMillis - ultimoTempoColeta >= intervaloColeta) {
      ultimoTempoColeta = currentMillis;

      int entradas = conta_Sequencias(binariosMinutoEntrada, totalBinariosEntrada, "entrada");
      int saidas = conta_Sequencias(binariosMinutoSaida, totalBinariosSaida, "saida");

      totalEntradasAcumuladas += entradas;
      totalSaidasAcumuladas += saidas;

      bufferEntradas[minutoAtual] = entradas;
      bufferSaidas[minutoAtual] = saidas;

      Serial.print("Minuto ");
      Serial.print(minutoAtual + 1);
      Serial.print(" -> Entraram: ");
      Serial.print(entradas);
      Serial.print(" | Saíram: ");
      Serial.println(saidas);

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Entrou: ");
      lcd.print(totalEntradasAcumuladas);
      lcd.setCursor(0, 1);
      lcd.print("Saiu: ");
      lcd.print(totalSaidasAcumuladas);

      totalBinariosEntrada = 0;
      totalBinariosSaida = 0;
      minutoAtual++;

      if (minutoAtual == 5) {
        enviarRelatorioJSON();
        minutoAtual = 0;

        // Zera os acumuladores após o relatório
        totalEntradasAcumuladas = 0;
        totalSaidasAcumuladas = 0;
      }
    }
  }
}

// ======== FUNÇÕES DE SENSOR ========
void verifica_MudancaEstadoEntrada(unsigned long t) {
  static int estado1 = LOW, estado2 = LOW;
  int atual1 = digitalRead(sensorEntrada1);
  int atual2 = digitalRead(sensorEntrada2);

  if (atual1 != estado1 || atual2 != estado2) {
    estado1 = atual1;
    estado2 = atual2;
    if (totalBinariosEntrada < 120)
      binariosMinutoEntrada[totalBinariosEntrada++] = (atual1 << 1) | atual2;
  }
}

void verifica_MudancaEstadoSaida(unsigned long t) {
  static int estado1 = LOW, estado2 = LOW;
  int atual1 = digitalRead(sensorSaida1);
  int atual2 = digitalRead(sensorSaida2);

  if (atual1 != estado1 || atual2 != estado2) {
    estado1 = atual1;
    estado2 = atual2;
    if (totalBinariosSaida < 120)
      binariosMinutoSaida[totalBinariosSaida++] = (atual1 << 1) | atual2;
  }
}

int conta_Sequencias(int binarios[], int total, String tipo) {
  int contador = 0;
  for (int i = 0; i < total - 2; i++) {
    if (tipo == "entrada" && binarios[i] == 3 && binarios[i + 1] == 1 && binarios[i + 2] == 0) contador++;
    if (tipo == "saida" && binarios[i] == 3 && binarios[i + 1] == 2 && binarios[i + 2] == 0) contador++;
  }
  return contador;
}

// ======== JSON ========
void enviarRelatorioJSON() {
  int totalE = 0, totalS = 0;
  String json = "{";
  json += "\"entradas\":[";
  for (int i = 0; i < 5; i++) {
    totalE += bufferEntradas[i];
    json += String(bufferEntradas[i]);
    if (i < 4) json += ",";
  }
  json += "],\"saidas\":[";
  for (int i = 0; i < 5; i++) {
    totalS += bufferSaidas[i];
    json += String(bufferSaidas[i]);
    if (i < 4) json += ",";
  }
  json += "],\"total_entradas\":" + String(totalE);
  json += ",\"total_saidas\":" + String(totalS);

  float temp = obterTemperatura();
  float umid = obterUmidade();

  json += ",\"temperatura\":" + String(temp, 1);
  json += ",\"umidade\":" + String(umid, 1);
  json += "}";

  Serial.println(json);
}

// ======== LEITURA DE SENSOR (valores reais) ========
float obterTemperatura() {
  dht.temperature().getEvent(&event);
  if (isnan(event.temperature)) return -999.0;
  return event.temperature;
}

float obterUmidade() {
  dht.humidity().getEvent(&event);
  if (isnan(event.relative_humidity)) return -999.0;
  return event.relative_humidity;
}

void exibe_Temperatura(bool exibirNoLCD) {
  dht.temperature().getEvent(&event);
  if (!isnan(event.temperature)) {
    if (exibirNoLCD) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Temp Ext ");
      lcd.print(event.temperature);
      lcd.print(" C");
    }
  } else {
    Serial.println("Erro ao ler a temperatura!");
    if (exibirNoLCD) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Temp Ext: ERROR");
    }
  }
}

String exibe_Umidade(bool exibirNoLCD) {
  dht.humidity().getEvent(&event);
  if (!isnan(event.relative_humidity)) {
    float umidade = event.relative_humidity;
    if (exibirNoLCD) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Umid Ext ");
      lcd.print(umidade, 1);
      lcd.print("%");
    }
    return "Umid Ext: " + String(umidade, 1) + "%";
  } else {
    if (exibirNoLCD) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Umid Ext: ERROR");
    }
    return "Erro ao ler umidade!";
  }
}

// ======== MENU ========
void cria_Menu(int menu, int tecla) {
  if (menu == 0) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Modo Operacao");
  }
}

int verifica_Menu(int tecla, int atual) {
  if (tecla > 60 && tecla <= 200) {
    lcd.clear();
    lcd.setCursor(7, 0);
    lcd.print("Up");
    atual++;
    if (atual > (num_Menu - 1)) atual = 0;
    return atual;
  } else if (tecla > 200 && tecla <= 400) {
    lcd.clear();
    lcd.setCursor(6, 1);
    lcd.print("Down");
    atual--;
    if (atual < 0) atual = num_Menu - 1;
    return atual;
  }
  return atual;
}

void atualiza_Menu(int menu, int tecla) {
  lcd.clear();

  switch (menu) {
    case 0:
      atualiza_Modo_Operacao(tecla, menu);
      break;
    case 1:
      lcd.setCursor(0, 0);
      lcd.print("Luminosidade");
      delay(2000);
      lcd.setCursor(0, 1);
      lcd.print(exibe_Luminosidade());
      break;
    case 2:
      lcd.setCursor(0, 0);
      lcd.print("Temperatura");
      delay(2000);
      break;
    case 3:
      lcd.setCursor(0, 0);
      lcd.print("Umidade");
      delay(2000);
      break;
    case 4:
      lcd.setCursor(0, 0);
      lcd.print("Vel. Sensor");
      delay(2000);
      break;
    case 5:
      lcd.setCursor(0, 0);
      lcd.print("Entrada Saida");
      delay(2000);
      lcd.clear();
      break;
  }
}

String exibe_Luminosidade() {
  int luminosidade = random(0, 100);
  return String(luminosidade) + " %";
}

void atualiza_Modo_Operacao(int tecla, int atual) {
  if (menu_Atual != 0) return;

  if (tecla < 60) modoOperacao = 0;
  else if (tecla > 400 && tecla <= 600) modoOperacao = 1;

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Modo Operacao");
  lcd.setCursor(0, 1);

  if (modoOperacao == 0)
    lcd.print(" Testes|Final <");
  else
    lcd.print(" > Testes|Final ");
}

int atualiza_Velocidade_Sensor(int tecla, int atual) {
  if (menu_Atual != 4) return 0;

  if (tecla < 60) intervalCheck += 50;
  else if (tecla > 400 && tecla <= 600) {
    intervalCheck -= 50;
    if (intervalCheck < 50) intervalCheck = 50;
  }

  if (intervalCheck > 2000) intervalCheck = 2000;

  lcd.setCursor(0, 0);
  lcd.print("Velocidade m/s:");
  lcd.setCursor(0, 1);
  lcd.print(intervalCheck);

  return intervalCheck;
}
