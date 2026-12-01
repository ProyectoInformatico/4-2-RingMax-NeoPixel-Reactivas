#include <Adafruit_NeoPixel.h>
#include <LiquidCrystal.h>
#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// Configuracion
const bool BOTONES_ACTIVOS_EN_ALTO = false;
const bool INVERTIR_ENCODER = false;
const uint8_t PASOS_POR_DETENTE = 4;
const bool ANILLO_DESDE_AFUERA = true;
const uint8_t BRILLO_MAXIMO = 25;
const uint16_t LIMITE_CORRIENTE_MA = 120;
const uint8_t VOLUMEN_INICIAL = 10;

// Pines
const uint8_t PIN_BOTON_1 = 2;
const uint8_t PIN_BOTON_2 = 3;
const uint8_t PIN_ANILLO = 6;
const uint8_t PIN_MP3_RX = 7;
const uint8_t PIN_MP3_TX = 13;
const uint8_t PIN_ENC_CLK = A3;
const uint8_t PIN_ENC_DT = A2;
const uint8_t PIN_ENC_SW = A1;

// Tiempos
const uint8_t ANTIRREBOTE_MS = 40;
const uint16_t DOBLE_PULSACION_MS = 350;
const uint16_t PULSACION_LARGA_MS = 3000;
const uint16_t AVISO_MS = 1500;
const uint16_t PASO_MARQUESINA_MS = 350;
const uint16_t ESPERA_MARQUESINA_MS = 1200;
const uint8_t REFRESCO_LCD_MS = 50;
const uint8_t INTERVALO_CUADRO_MS = 30;
const uint8_t PAUSA_ANIM_GIRO_MS = 120;
const uint8_t PAUSA_ANIM_RX_MS = 15;
const uint8_t SEPARACION_CMD_MS = 100;
const uint16_t REENVIO_VOLUMEN_MS = 400;
const uint16_t MARGEN_FIN_MS = 1500;
const uint16_t GRACIA_FIN_MS = 5000;

// Volumen
const uint8_t VOLUMEN_MAX = 20;
const uint8_t VOLUMEN_MAX_DFPLAYER = 30;

// Canciones
const uint8_t CARPETA_SD = 1;

enum Estilo : uint8_t { REGGAETON, TRAP };

struct Cancion {
  char titulo[17];
  char artista[11];
  uint16_t duracion;
  uint8_t bpm;
  uint8_t estilo;
  int16_t desfaseMs;
};

const Cancion CANCIONES[] PROGMEM = {
  { "Corazon",       "Maluma", 214, 100, REGGAETON, 0 },
  { "El Perdedor",   "Maluma", 209,  84, REGGAETON, 0 },
  { "Felices los 4", "Maluma", 230,  94, REGGAETON, 0 },
  { "Borro Casette", "Maluma", 221,  88, REGGAETON, 0 },
  { "Hawai",         "Maluma", 201,  90, REGGAETON, 0 },
  { "Cuatro Babys",  "Maluma", 278, 130, TRAP,      0 }
};
const uint8_t NUM_CANCIONES = sizeof(CANCIONES) / sizeof(CANCIONES[0]);

const uint16_t PATRON_BOMBO[] = { 0x1111, 0x0481 };
const uint16_t PATRON_CAJA[] = { 0x4848, 0x0100 };
const uint16_t PATRON_PLATILLO[] = { 0x5555, 0xFFFF };

// Textos y caracteres
const char TEXTO_INICIO[] PROGMEM = "Presione cualquier bot\x08" "n para iniciar.";
const uint8_t LETRA_O_ACENTO[8] PROGMEM = { 0b00010, 0b00100, 0b01110, 0b10001, 0b10001, 0b10001, 0b01110, 0b00000 };

// Anillo
const uint8_t NUM_LEDS = 61;
const uint8_t NUM_AROS = 5;
const uint8_t LEDS_AROS[NUM_AROS] = { 24, 16, 12, 8, 1 };
const uint8_t NUM_ANIMACIONES = 4;
const uint8_t GOLPE_BOMBO = 1;
const uint8_t GOLPE_CAJA = 2;
const uint8_t GOLPE_PLATILLO = 4;
const uint8_t GOLPE_FRASE = 8;

// Estados
enum Pantalla : uint8_t { INICIO, BIBLIOTECA, REPRODUCCION };
enum Evento : uint8_t { NADA, SIMPLE, DOBLE, LARGO };
enum Accion : uint8_t { NINGUNA, REPRODUCIR, PAUSAR, REANUDAR, DETENER };
enum Aviso : uint8_t { SIN_AVISO, AVISO_VOLUMEN, AVISO_SILENCIO, AVISO_SD };

struct Boton {
  uint8_t pin;
  bool activoEnAlto;
  bool presionado;
  bool lectura;
  unsigned long tLectura;
  unsigned long tPresion;
  unsigned long tSuelta;
  uint8_t clics;
  bool largoHecho;
};

// Objetos
Adafruit_NeoPixel anillo(NUM_LEDS, PIN_ANILLO, NEO_GRB + NEO_KHZ800);
LiquidCrystal lcd(12, 11, 5, 4, 9, 8);
SoftwareSerial mp3Serial(PIN_MP3_RX, PIN_MP3_TX);
DFRobotDFPlayerMini mp3;

Boton boton1 = { PIN_BOTON_1, BOTONES_ACTIVOS_EN_ALTO, false, false, 0, 0, 0, 0, false };
Boton boton2 = { PIN_BOTON_2, BOTONES_ACTIVOS_EN_ALTO, false, false, 0, 0, 0, 0, false };
Boton botonEncoder = { PIN_ENC_SW, false, false, false, 0, 0, 0, 0, false };

// Variables
Pantalla pantalla = INICIO;
uint8_t cancionElegida = 0;
uint8_t cancionActual = 0;
Cancion datos;
bool pausado = false;
uint8_t animacion = 0;

uint8_t volumen = VOLUMEN_INICIAL;
bool silenciado = false;
uint8_t volumenEnviado = 255;
Accion accionPendiente = NINGUNA;
unsigned long tUltimoComando = 0;
unsigned long tUltimoEnvioVolumen = 0;
unsigned long tUltimoRx = 0;
bool usarCarpeta = true;
int16_t archivosSD = -1;

uint16_t ultimoTCNT1 = 0;
uint32_t ticksCancion = 0;
bool relojCorriendo = false;

uint32_t ultimoPaso = 0xFFFFFFFF;
uint8_t energiaBombo = 0;
uint8_t energiaCaja = 0;
uint8_t energiaFrase = 0;
uint8_t golpes = 0;
uint8_t tonoBase = 0;
uint8_t giroRueda = 0;

uint8_t encAnterior = 0b11;
int8_t encAcumulado = 0;
unsigned long tUltimoGiro = 0;

uint8_t anguloLed[NUM_LEDS];
uint8_t aroLed[NUM_LEDS];
unsigned long tUltimoCuadro = 0;
bool pausaMostrada = false;

char lcdDeseado[32];
char lcdMostrado[32];
uint8_t cursorLCD = 0xFF;
unsigned long tComposicion = 0;
char textoMarquesina[48];
uint8_t largoMarquesina = 0;
uint8_t desplazamiento = 0;
unsigned long tMarquesina = 0;
Aviso aviso = SIN_AVISO;
unsigned long tFinAviso = 0;

// Reloj de la cancion
void iniciarReloj() {
  TCCR1A = 0;
  TCCR1B = _BV(CS12) | _BV(CS10);
  TIMSK1 = 0;
  ultimoTCNT1 = TCNT1;
}

void reiniciarReloj() {
  ticksCancion = 0;
  relojCorriendo = false;
  ultimoPaso = 0xFFFFFFFF;
  energiaBombo = 0;
  energiaCaja = 0;
  energiaFrase = 0;
  golpes = 0;
}

void avanzarReloj() {
  uint16_t ahora = TCNT1;
  uint16_t diferencia = ahora - ultimoTCNT1;
  ultimoTCNT1 = ahora;
  if (relojCorriendo) ticksCancion += diferencia;
}

uint32_t msCancion() {
  return ticksCancion * 8 / 125;
}

// Pantalla LCD
void ponerTexto(uint8_t fila, const char *texto) {
  char *destino = lcdDeseado + fila * 16;
  uint8_t i = 0;
  for (; i < 16 && texto[i] != '\0'; i++) destino[i] = texto[i];
  for (; i < 16; i++) destino[i] = ' ';
}

void ponerCentrado(uint8_t fila, const char *texto) {
  uint8_t largo = strlen(texto);
  if (largo > 16) largo = 16;
  uint8_t margen = (16 - largo + 1) / 2;
  char *destino = lcdDeseado + fila * 16;
  for (uint8_t i = 0; i < 16; i++) {
    destino[i] = (i >= margen && i < margen + largo) ? texto[i - margen] : ' ';
  }
}

void ponerCentradoP(uint8_t fila, PGM_P texto) {
  char buffer[17];
  strncpy_P(buffer, texto, 16);
  buffer[16] = '\0';
  ponerCentrado(fila, buffer);
}

void servicioLCD() {
  for (uint8_t i = 0; i < 32; i++) {
    if (lcdDeseado[i] == lcdMostrado[i]) continue;
    if (cursorLCD != i) lcd.setCursor(i & 15, i >> 4);
    lcd.write((uint8_t)lcdDeseado[i]);
    lcdMostrado[i] = lcdDeseado[i];
    cursorLCD = ((i & 15) == 15) ? 0xFF : i + 1;
    return;
  }
}

void volcarLCD() {
  for (uint8_t k = 0; k < 32; k++) servicioLCD();
}

void crearCaracteres() {
  uint8_t glifo[8];
  memcpy_P(glifo, LETRA_O_ACENTO, 8);
  lcd.createChar(0, glifo);
  for (uint8_t k = 0; k <= 5; k++) {
    uint8_t relleno = (0x1F << (5 - k)) & 0x1F;
    for (uint8_t fila = 0; fila < 8; fila++) {
      if (fila == 0 || fila == 7) glifo[fila] = 0;
      else if (fila == 3 || fila == 4) glifo[fila] = 0x1F;
      else glifo[fila] = relleno;
    }
    lcd.createChar(1 + k, glifo);
  }
}

uint8_t nivelCelda(uint8_t lleno, uint8_t celda) {
  int16_t nivel = (int16_t)lleno - celda * 5;
  if (nivel < 0) return 0;
  if (nivel > 5) return 5;
  return nivel;
}

void reiniciarMarquesina() {
  if (pantalla == INICIO) {
    strcpy_P(textoMarquesina, TEXTO_INICIO);
  } else if (pantalla == BIBLIOTECA) {
    Cancion c;
    memcpy_P(&c, &CANCIONES[cancionElegida], sizeof(Cancion));
    snprintf_P(textoMarquesina, sizeof(textoMarquesina), PSTR("%s - %s"), c.titulo, c.artista);
  } else {
    strcpy(textoMarquesina, datos.titulo);
  }
  largoMarquesina = strlen(textoMarquesina);
  desplazamiento = 0;
  tMarquesina = millis() + ESPERA_MARQUESINA_MS;
}

void ponerMarquesina(uint8_t fila) {
  if (largoMarquesina <= 16) {
    ponerCentrado(fila, textoMarquesina);
    return;
  }
  char linea[17];
  for (uint8_t i = 0; i < 16; i++) {
    uint8_t posicion = (desplazamiento + i) % (largoMarquesina + 4);
    linea[i] = (posicion < largoMarquesina) ? textoMarquesina[posicion] : ' ';
  }
  linea[16] = '\0';
  ponerTexto(fila, linea);
}

void mostrarAviso(Aviso tipo, uint16_t duracion) {
  aviso = tipo;
  tFinAviso = millis() + duracion;
}

// Navegacion
uint8_t volumenParaDFPlayer() {
  if (silenciado) return 0;
  return ((uint16_t)volumen * VOLUMEN_MAX_DFPLAYER + VOLUMEN_MAX / 2) / VOLUMEN_MAX;
}

void reproducirCancion(uint8_t indice) {
  cancionActual = indice;
  memcpy_P(&datos, &CANCIONES[indice], sizeof(Cancion));
  pantalla = REPRODUCCION;
  pausado = false;
  pausaMostrada = false;
  reiniciarReloj();
  accionPendiente = REPRODUCIR;
  reiniciarMarquesina();
}

void siguienteCancion() {
  reproducirCancion((cancionActual + 1) % NUM_CANCIONES);
}

void cancionAnterior() {
  if (cancionActual == 0) reproducirCancion(0);
  else reproducirCancion(cancionActual - 1);
}

void pausarOReanudar() {
  pausado = !pausado;
  pausaMostrada = false;
  accionPendiente = pausado ? PAUSAR : REANUDAR;
}

void irABiblioteca() {
  pantalla = BIBLIOTECA;
  cancionElegida = 0;
  reiniciarMarquesina();
}

void irAInicio() {
  if (pantalla == REPRODUCCION) accionPendiente = DETENER;
  pantalla = INICIO;
  pausado = false;
  reiniciarReloj();
  reiniciarMarquesina();
}

void alternarSilencio() {
  silenciado = !silenciado;
  mostrarAviso(silenciado ? AVISO_SILENCIO : AVISO_VOLUMEN, AVISO_MS);
}

// Botones
bool leerApretado(const Boton &b) {
  return (digitalRead(b.pin) == HIGH) == b.activoEnAlto;
}

void iniciarBoton(Boton &b) {
  b.presionado = leerApretado(b);
  b.lectura = b.presionado;
  b.tLectura = millis();
  b.tPresion = millis();
  b.largoHecho = b.presionado;
}

Evento leerEvento(Boton &b, bool admiteDoble, bool admiteLargo) {
  bool lectura = leerApretado(b);
  if (lectura != b.lectura) {
    b.lectura = lectura;
    b.tLectura = millis();
  }
  if (b.lectura != b.presionado && millis() - b.tLectura >= ANTIRREBOTE_MS) {
    b.presionado = b.lectura;
    if (b.presionado) {
      b.tPresion = millis();
      b.largoHecho = false;
    } else if (!b.largoHecho) {
      b.tSuelta = millis();
      b.clics++;
      if (!admiteDoble) {
        b.clics = 0;
        return SIMPLE;
      }
      if (b.clics >= 2) {
        b.clics = 0;
        return DOBLE;
      }
    }
  }
  if (admiteLargo && b.presionado && !b.largoHecho && millis() - b.tPresion >= PULSACION_LARGA_MS) {
    b.largoHecho = true;
    b.clics = 0;
    return LARGO;
  }
  if (!b.presionado && b.clics == 1 && millis() - b.tSuelta >= DOBLE_PULSACION_MS) {
    b.clics = 0;
    return SIMPLE;
  }
  return NADA;
}

void leerBotones() {
  bool enReproduccion = (pantalla == REPRODUCCION);
  Evento e1 = leerEvento(boton1, enReproduccion, true);
  Evento e2 = leerEvento(boton2, enReproduccion, false);
  Evento eEncoder = leerEvento(botonEncoder, false, false);

  if (eEncoder == SIMPLE) alternarSilencio();

  if (e1 == LARGO) {
    irAInicio();
    return;
  }

  switch (pantalla) {
    case INICIO:
      if (e1 == SIMPLE || e2 == SIMPLE) irABiblioteca();
      break;
    case BIBLIOTECA:
      if (e1 == SIMPLE) {
        cancionElegida = (cancionElegida + 1) % NUM_CANCIONES;
        reiniciarMarquesina();
      }
      if (e2 == SIMPLE) reproducirCancion(cancionElegida);
      break;
    case REPRODUCCION:
      if (e1 == SIMPLE) animacion = (animacion + 1) % NUM_ANIMACIONES;
      if (e1 == DOBLE) cancionAnterior();
      if (e2 == SIMPLE) pausarOReanudar();
      if (e2 == DOBLE) siguienteCancion();
      break;
  }
}

// Encoder
void procesarGiro(int8_t paso) {
  tUltimoGiro = millis();
  if (silenciado) {
    mostrarAviso(AVISO_SILENCIO, AVISO_MS);
    return;
  }
  int8_t nuevo = (int8_t)volumen + paso;
  if (nuevo < 0) nuevo = 0;
  if (nuevo > VOLUMEN_MAX) nuevo = VOLUMEN_MAX;
  volumen = nuevo;
  mostrarAviso(AVISO_VOLUMEN, AVISO_MS);
}

void leerEncoder() {
  static const int8_t TABLA[16] = { 0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0 };
  const int8_t UMBRAL = (PASOS_POR_DETENTE == 4) ? 3 : 2;

  uint8_t ab = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
  if (ab == encAnterior) return;
  encAcumulado += TABLA[(encAnterior << 2) | ab];
  encAnterior = ab;

  bool enReposo = (ab == 0b11) || (PASOS_POR_DETENTE == 2 && ab == 0b00);
  if (!enReposo) return;

  int8_t paso = 0;
  if (encAcumulado >= UMBRAL) paso = 1;
  else if (encAcumulado <= -UMBRAL) paso = -1;
  encAcumulado = 0;
  if (paso == 0) return;
  if (INVERTIR_ENCODER) paso = -paso;
  procesarGiro(paso);
}

// DFPlayer
int16_t contarArchivos(bool enCarpeta) {
  for (uint8_t intento = 0; intento < 3; intento++) {
    int16_t cantidad = enCarpeta ? mp3.readFileCountsInFolder(CARPETA_SD) : mp3.readFileCounts();
    if (cantidad >= 0) return cantidad;
  }
  return -1;
}

void controlarMP3() {
  if (mp3Serial.available()) tUltimoRx = millis();
  if (mp3.available()) {
    uint8_t tipo = mp3.readType();
    if (tipo == DFPlayerPlayFinished && pantalla == REPRODUCCION && !pausado &&
        accionPendiente == NINGUNA && msCancion() > GRACIA_FIN_MS) {
      siguienteCancion();
    }
  }

  if (pantalla == REPRODUCCION && !pausado && accionPendiente == NINGUNA &&
      msCancion() >= (uint32_t)datos.duracion * 1000 + MARGEN_FIN_MS) {
    siguienteCancion();
  }

  if (millis() - tUltimoComando < SEPARACION_CMD_MS) return;

  if (accionPendiente != NINGUNA) {
    switch (accionPendiente) {
      case REPRODUCIR:
        if (usarCarpeta) mp3.playFolder(CARPETA_SD, cancionActual + 1);
        else mp3.play(cancionActual + 1);
        relojCorriendo = true;
        break;
      case PAUSAR:
        mp3.pause();
        relojCorriendo = false;
        break;
      case REANUDAR:
        mp3.start();
        relojCorriendo = true;
        break;
      case DETENER:
        mp3.stop();
        break;
      default:
        break;
    }
    accionPendiente = NINGUNA;
    tUltimoComando = millis();
    return;
  }

  uint8_t destino = volumenParaDFPlayer();
  if (destino != volumenEnviado &&
      (millis() - tUltimoGiro >= 150 || millis() - tUltimoEnvioVolumen >= REENVIO_VOLUMEN_MS)) {
    mp3.volume(destino);
    volumenEnviado = destino;
    tUltimoComando = millis();
    tUltimoEnvioVolumen = millis();
  }
}

// Ritmo
void actualizarRitmo() {
  if (pantalla != REPRODUCCION || !relojCorriendo) return;
  int32_t t = (int32_t)msCancion() - datos.desfaseMs;
  if (t < 0) return;
  uint32_t paso = (uint32_t)t * datos.bpm * 4 / 60000;
  if (paso == ultimoPaso) return;
  ultimoPaso = paso;

  uint8_t posicion = paso % 16;
  uint8_t estilo = datos.estilo;
  if (posicion == 0) {
    tonoBase += 24;
    if ((paso / 16) % 4 == 0) {
      tonoBase += 64;
      energiaFrase = 255;
      golpes |= GOLPE_FRASE;
    }
  }
  if ((PATRON_BOMBO[estilo] >> posicion) & 1) {
    energiaBombo = 255;
    golpes |= GOLPE_BOMBO;
  }
  if ((PATRON_CAJA[estilo] >> posicion) & 1) {
    energiaCaja = 255;
    golpes |= GOLPE_CAJA;
  }
  if ((PATRON_PLATILLO[estilo] >> posicion) & 1) {
    golpes |= GOLPE_PLATILLO;
  }
}

void decaerEnergias() {
  energiaBombo = ((uint16_t)energiaBombo * 205) >> 8;
  energiaCaja = ((uint16_t)energiaCaja * 190) >> 8;
  energiaFrase = ((uint16_t)energiaFrase * 170) >> 8;
}

// Anillo NeoPixel
uint8_t ledFisico(uint8_t logico) {
  return ANILLO_DESDE_AFUERA ? logico : NUM_LEDS - 1 - logico;
}

void calcularGeometria() {
  uint8_t logico = 0;
  for (uint8_t aro = 0; aro < NUM_AROS; aro++) {
    for (uint8_t k = 0; k < LEDS_AROS[aro]; k++, logico++) {
      uint8_t fisico = ledFisico(logico);
      anguloLed[fisico] = (uint16_t)k * 256 / LEDS_AROS[aro];
      aroLed[fisico] = aro;
    }
  }
}

uint8_t mayor(uint8_t a, uint8_t b) {
  return a > b ? a : b;
}

void limitarCorriente() {
  uint8_t *p = anillo.getPixels();
  uint32_t suma = 0;
  for (uint16_t k = 0; k < NUM_LEDS * 3; k++) suma += p[k];
  const uint32_t SUMA_MAXIMA = (uint32_t)LIMITE_CORRIENTE_MA * 255 / 20;
  if (suma <= SUMA_MAXIMA) return;
  uint16_t escala = SUMA_MAXIMA * 256 / suma;
  for (uint16_t k = 0; k < NUM_LEDS * 3; k++) p[k] = ((uint16_t)p[k] * escala) >> 8;
}

void animEspera() {
  unsigned long t = millis();
  uint8_t fase = (uint32_t)(t % 6000) * 256 / 6000;
  uint8_t luz = 40 + (uint16_t)Adafruit_NeoPixel::sine8(fase) * 100 / 255;
  uint16_t giro = (uint16_t)(t * 6);
  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    uint16_t tono = giro + ((uint16_t)anguloLed[i] << 8);
    anillo.setPixelColor(i, anillo.ColorHSV(tono, 230, luz));
  }
}

void animVumetro() {
  uint8_t nivel = mayor(energiaBombo, (uint16_t)energiaCaja * 3 / 4);
  uint16_t alcance = (uint16_t)nivel * 5 + 40;
  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    uint8_t desdeCentro = 4 - aroLed[i];
    int16_t luz = (int16_t)alcance - desdeCentro * 255;
    if (luz < 0) luz = 0;
    if (luz > 255) luz = 255;
    uint16_t tono = 21845 - desdeCentro * 5461;
    anillo.setPixelColor(i, anillo.gamma32(anillo.ColorHSV(tono, 255, luz)));
  }
}

void animPulso() {
  uint8_t luz = 30 + (uint16_t)energiaBombo * 225 / 255;
  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    uint16_t tono = ((uint16_t)tonoBase << 8) + aroLed[i] * 3000;
    uint32_t color = anillo.gamma32(anillo.ColorHSV(tono, 255, luz));
    if (aroLed[i] == 0 && energiaCaja > 60) color = anillo.Color(energiaCaja, energiaCaja, energiaCaja);
    if (energiaFrase > 120) color = anillo.Color(energiaFrase, energiaFrase, energiaFrase);
    anillo.setPixelColor(i, color);
  }
}

void animRueda() {
  giroRueda += 1 + (energiaBombo >> 5) + (energiaCaja >> 6);
  uint8_t luz = 70 + (uint16_t)mayor(energiaBombo, energiaCaja) * 185 / 255;
  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    uint8_t angulo = anguloLed[i] + giroRueda + aroLed[i] * 20;
    anillo.setPixelColor(i, anillo.gamma32(anillo.ColorHSV((uint16_t)angulo << 8, 255, luz)));
  }
}

void animDestellos() {
  uint8_t *p = anillo.getPixels();
  for (uint16_t k = 0; k < NUM_LEDS * 3; k++) p[k] = ((uint16_t)p[k] * 190) >> 8;
  if (golpes & GOLPE_PLATILLO) {
    for (uint8_t n = 0; n < 2; n++) anillo.setPixelColor(random(NUM_LEDS), anillo.ColorHSV(random(65536), 200, 255));
  }
  if (golpes & GOLPE_CAJA) {
    for (uint8_t n = 0; n < 6; n++) anillo.setPixelColor(random(NUM_LEDS), anillo.Color(255, 255, 255));
  }
  if (golpes & GOLPE_BOMBO) {
    uint32_t color = anillo.ColorHSV((uint16_t)tonoBase << 8, 255, 255);
    for (uint8_t i = 0; i < NUM_LEDS; i++) {
      if (aroLed[i] >= 3) anillo.setPixelColor(i, color);
    }
  }
  if (golpes & GOLPE_FRASE) {
    for (uint8_t n = 0; n < 20; n++) anillo.setPixelColor(random(NUM_LEDS), anillo.ColorHSV(random(65536), 255, 255));
  }
}

void actualizarAnillo() {
  if (millis() - tUltimoGiro < PAUSA_ANIM_GIRO_MS) return;
  if (millis() - tUltimoRx < PAUSA_ANIM_RX_MS) return;

  if (pantalla == REPRODUCCION && pausado) {
    if (!pausaMostrada) {
      anillo.clear();
      anillo.show();
      pausaMostrada = true;
    }
    return;
  }

  if (millis() - tUltimoCuadro < INTERVALO_CUADRO_MS) return;
  tUltimoCuadro = millis();

  if (pantalla != REPRODUCCION) {
    animEspera();
  } else {
    switch (animacion) {
      case 0: animVumetro(); break;
      case 1: animPulso(); break;
      case 2: animRueda(); break;
      default: animDestellos(); break;
    }
    decaerEnergias();
    golpes = 0;
  }
  limitarCorriente();
  anillo.show();
}

// Contenido de la pantalla
void componerProgreso() {
  uint32_t total = (uint32_t)datos.duracion * 1000;
  uint32_t ms = msCancion();
  if (ms > total) ms = total;
  uint16_t segundos = ms / 1000;

  char linea[17];
  snprintf_P(linea, sizeof(linea), PSTR("%u:%02u        %u:%02u"),
             segundos / 60, segundos % 60, datos.duracion / 60, datos.duracion % 60);
  uint8_t lleno = ms * 30 / total;
  for (uint8_t c = 0; c < 6; c++) linea[5 + c] = 1 + nivelCelda(lleno, c);
  if (pausado && (millis() / 500) % 2) memset(linea, ' ', 4);
  ponerTexto(1, linea);
}

void componerAviso() {
  char linea[17];
  if (aviso == AVISO_SILENCIO) {
    ponerCentradoP(1, PSTR("SILENCIO"));
    return;
  }
  if (aviso == AVISO_SD) {
    if (archivosSD < 0) {
      ponerCentradoP(1, PSTR("MP3 no responde"));
    } else if (archivosSD == 0) {
      ponerCentradoP(1, PSTR("Revisar microSD"));
    } else {
      if (usarCarpeta) snprintf_P(linea, sizeof(linea), PSTR("%d en carpeta %02u"), archivosSD, CARPETA_SD);
      else snprintf_P(linea, sizeof(linea), PSTR("%d en la raiz"), archivosSD);
      ponerCentrado(1, linea);
    }
    return;
  }
  snprintf_P(linea, sizeof(linea), PSTR("VOLUMEN     %3u%%"), volumen * 5);
  for (uint8_t c = 0; c < 4; c++) linea[8 + c] = 1 + nivelCelda(volumen, c);
  ponerTexto(1, linea);
}

void actualizarLCD() {
  if (largoMarquesina > 16 && (long)(millis() - tMarquesina) >= 0) {
    desplazamiento = (desplazamiento + 1) % (largoMarquesina + 4);
    tMarquesina = millis() + (desplazamiento == 0 ? ESPERA_MARQUESINA_MS : PASO_MARQUESINA_MS);
  }
  if (aviso != SIN_AVISO && (long)(millis() - tFinAviso) >= 0) aviso = SIN_AVISO;

  if (millis() - tComposicion < REFRESCO_LCD_MS) return;
  tComposicion = millis();

  char linea[17];
  switch (pantalla) {
    case INICIO:
      ponerCentradoP(0, PSTR("REPRODUCTOR MP3"));
      ponerMarquesina(1);
      break;
    case BIBLIOTECA:
      snprintf_P(linea, sizeof(linea), PSTR("CANCIONES: %u/%u"), cancionElegida + 1, NUM_CANCIONES);
      ponerTexto(0, linea);
      ponerMarquesina(1);
      break;
    default:
      ponerMarquesina(0);
      componerProgreso();
      break;
  }
  if (aviso != SIN_AVISO) componerAviso();
}

// Programa principal
void setup() {
  pinMode(PIN_BOTON_1, BOTONES_ACTIVOS_EN_ALTO ? INPUT : INPUT_PULLUP);
  pinMode(PIN_BOTON_2, BOTONES_ACTIVOS_EN_ALTO ? INPUT : INPUT_PULLUP);
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  iniciarBoton(boton1);
  iniciarBoton(boton2);
  iniciarBoton(botonEncoder);
  encAnterior = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
  randomSeed(analogRead(A5));

  lcd.begin(16, 2);
  crearCaracteres();
  ponerCentradoP(0, PSTR("REPRODUCTOR MP3"));
  ponerCentradoP(1, PSTR("Iniciando..."));
  volcarLCD();

  anillo.begin();
  anillo.setBrightness(BRILLO_MAXIMO);
  anillo.clear();
  anillo.show();
  calcularGeometria();

  mp3Serial.begin(9600);
  mp3.begin(mp3Serial, false, true);
  int16_t enCarpeta = contarArchivos(true);
  usarCarpeta = (enCarpeta > 0);
  archivosSD = usarCarpeta ? enCarpeta : contarArchivos(false);
  volumenEnviado = volumenParaDFPlayer();
  mp3.volume(volumenEnviado);
  tUltimoComando = millis();

  iniciarReloj();
  irAInicio();
  mostrarAviso(AVISO_SD, 3000);
}

void loop() {
  avanzarReloj();
  leerEncoder();
  leerBotones();
  controlarMP3();
  actualizarRitmo();
  leerEncoder();
  actualizarAnillo();
  leerEncoder();
  actualizarLCD();
  servicioLCD();
}
