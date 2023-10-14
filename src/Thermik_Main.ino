#include "rm67162.h"
#include "animation.h"
#include <TFT_eSPI.h>
#include "NotoSansBold15.h"
#include "NotoSansBold36.h"
#include "NotoSansMonoSCB20.h"

#include "Latin_Hiragana_24.h"

TFT_eSPI tft = TFT_eSPI();
TFT_eSprite sprite = TFT_eSprite(&tft);

float batteryVoltage; 


//colors
#define gray 0x2A0A
#define lines 0x8C71

#define DEF_U0 3.25
#define DEF_U1 4.25
#define DEF_A0 1867
#define DEF_A1 2517


int x, y;
int n = -1;

//graph variables
const int ylines = 8;
const int n_sensors = 3;
int fromTop = 0;
int fromLeft = 0;
int xTxt = 25;
const byte xisens = 180;
const byte xVal = xisens+60;
const int w = 536;
const int h = 240;
const int xlines = int(round(float(w)/float(h) * ylines/4)) * 3;
const byte max_zoom = 4;
int brightness = 255;
const int zooms[max_zoom] = {1, 2, 5, 10};
int fromBottom=fromTop+h;
const int n_values = w * (zooms[max_zoom-1]) + 1;
float Temp[n_sensors][n_values];
float Wind[n_sensors][n_values];
const int n_batt[3]={1000,500,100};
int i_batt[3]={0,0,0};
float batt_in[3][2000]={};
float batt_avg[3]={} ;
const unsigned short TCol[] = { TFT_RED, TFT_MAGENTA, 0xF810, };
const unsigned short WCol[] = { TFT_BLUE, TFT_CYAN, 0x451F, };
unsigned short color_FG = TFT_WHITE;
unsigned short color_BG = TFT_BLACK;

float Tmax=-9999;
float Tmin=9999;
float Wmax=-99999;
float Tc=0;
float Wc=0;
float delta_T = 2;
float T_steps = 0;
float mindeltaT = .5;
float Tmean = 0;
float deltaW = 0;
int counter = 0;
int lastButton = 0;
int DisplayTimeout = 120*1000;
int DisplayDimmertime = 15*1000;

long startedT = 0;
int finded = 0;
int timeF = 0;

int aniFrame = 0;

bool rescale = true;

//.........................buttons
String battery;

const byte buttons[] = {21, 0};
const byte n_buttons = sizeof(buttons)/sizeof(buttons[0]);
bool button_state[n_buttons] = {};
bool button_last_state[n_buttons] = {};
unsigned long button_press_millis[n_buttons] = {};
unsigned long button_release_millis[n_buttons] = {};
bool button_long_release[n_buttons] = {};
bool button_long_press[n_buttons] = {};
bool button_short_release[n_buttons] = {};
// #define up 21
// #define down 0
#define led 38
// bool deb = 0;
// bool deb2 = 0;
byte zoomb = 0;
int zoom;
byte iSens = 0;
byte lastSensor = n_sensors;


//......................fps
bool evrySecond = 0;
double lastMillis=0;
String counterStrStr;

float prevMillis;
float interval=((60.0 * 1000.0 / float(w) ));

void setup() {
  Serial.begin(115200);
  delay(1000);
  float battsetup = V_Batt();
    for (int j = 0; j<3; j++){
      batt_avg[j] = battsetup;
  for (int i = 0; i<n_batt[0]; i++) {
      batt_in[j][i] = battsetup;
    }
  }
  for (int i = 0; i<n_buttons; i++) {
    pinMode(buttons[i], INPUT_PULLUP);
    button_last_state[i] = false;
    button_state[i] = false;
    button_press_millis[i] = millis();
    button_release_millis[i] = millis();
    button_long_release[i] = false;
    button_long_press[i] = false;
    button_short_release[i] = false;
  }
  pinMode(led, OUTPUT);
  sprite.createSprite(w, h);
  sprite.setSwapBytes(1);
  rm67162_init();  // amoled lcd initialization
  lcd_setRotation(3);
  for (int i = 0; i < n_values; i++){
    for (int j=0;j<n_sensors;j++){
      Temp[j][i] = 0;
      Wind[j][i] = 0;
    }
  }
  zoom = zooms[zoomb];
}

float V_Batt(){ 
  return ((float(analogRead(4)) - DEF_A0) / (DEF_A1- DEF_A0) * (DEF_U1-DEF_U0) + DEF_U0);
}
String BattString(){
  return String(V_Batt(),2) +"V";
}

void Graph(float values[n_values], float minV, float maxV, uint32_t color, bool solid) {
  float deltaV = maxV - minV;
  int delta_i = 5;
  int width = 1;
  if (solid) {
    delta_i=1;
    width = 2;
    }
  for (int i = 0; i > -min(w,n/zoom); i = i - delta_i) {
    int k0 = ((i* zoom + counter - zoom) + n_values*zoom ) % n_values ;
    int k1 = ((i* zoom + counter) + n_values*zoom) % n_values ;
    int j = i + w;
    for (int p = -width; p<width+1; p++){
      sprite.drawLine(j, h * (1 - (values[k0]-minV)/deltaV) + p, j + 1, h * (1 - (values[k1]-minV)/deltaV) + p, color);
    }
  }

} 

float getMax(float values[n_values]){
  float maxval = -999;
  for (int i = 0; i > -min(w,n/zoom); i--) {
    int k0 = ((i* zoom + counter - zoom) + n_values*zoom ) % n_values ;
    maxval = max(maxval, values[k0]);
  }
  return maxval;
}

float getMin(float values[n_values]){
  float minval = 9999;
  for (int i = 0; i > -min(w,n/zoom); i--) {
    int k0 = ((i* zoom + counter - zoom) + n_values*zoom ) % n_values ;
    minval = min(minval, values[k0]);
  }
  return minval;
}

void yScale() {
  
  if (rescale){
    Tmax = -9999;
    Tmin = 9999;
    Wmax = 2;
    lastSensor = iSens;
    rescale = false;
    for (int i = 0; i<n_sensors;i++){
      Tmax = max(Tmax, getMax(Temp[i]));
      Tmin = min(Tmin, getMin(Temp[i]));
      Wmax = max(Wmax, getMax(Wind[i]));
    }

  } else {
    float Tmaxold = Tmax;
    float Tminold = Tmin;
    for (int i=0;i<n_sensors;i++){
      Tmax = max(Tmax, Temp[i][counter]);
      Tmin = min(Tmin, Temp[i][counter]);
      Wmax = max(Wmax, Wind[i][counter]);
    }
    if (Tmin < Tminold && Tmax > Tmaxold){
      // if (Tmax-Tmin<2){
      //   float Tmean = (Tmax + Tmin)/2;
      //   Tmin = Tmean -1;
      //   Tmax = Tmean +1 ;
      // }

    } else if (Tmin < Tminold){
      Tmax = Tmaxold - Tminold + Tmin;
    } else if (Tmax>Tmaxold){
      Tmin = Tminold - Tmaxold + Tmax;
    }

  }
}

void drawSprite() {
  sprite.fillSprite(color_BG);

  //------------------------GRAPH-------------------------------
  sprite.setTextColor(color_FG, color_BG);
  sprite.loadFont(NotoSansBold15);
  sprite.setTextDatum(4);

  for (int i = 0; i < xlines; i ++) {
    x = int(round(w * (1-float(i) / xlines)));
    sprite.drawLine(x, 0, x, h, lines);
  }
  T_steps = pow(2, ceilf(log( max(mindeltaT, (Tmax - Tmin)/10))/log(2.)));
  float T_lb = T_steps * ceil(Tmin / T_steps);
  float T_ub = T_steps * ceil(Tmax / T_steps);
  float last_y = h+20;
  for (float T = T_lb; T < T_ub; T = T + T_steps){
    y = int(round(h * (1- (T-Tmin)/(Tmax-Tmin))));
    sprite.drawLine(0, y, w, y, lines);
    if (y<last_y){
      last_y = y-30;
      y = max(y, 10);
      y = min(y, h-10);
      sprite.drawString(String((T),1)+"°C", xTxt, y);
      sprite.drawString(String((T-Tmin)/(Tmax-Tmin)*Wmax,1)+"m/s",80, y);
    }

  }
  for (int i = 1; i<4; i++) {
    x = int(round(w*(1-float(i)/4)));
    sprite.drawString("-" + String((zoom * 15 * i)) + "s", x, h - 10);
  }

  Tc = Temp[iSens][counter];
  Wc = Wind[iSens][counter];
  sprite.drawString(String(Tc,1)+"°C", xVal, 10);
  sprite.drawString(String(Wc,1)+"m/s", xVal, 30);
  sprite.drawString(BattString(), xisens, h-10);
  
  sprite.unloadFont();
  sprite.setTextDatum(0);
  sprite.setTextColor(color_FG, color_BG);
  sprite.drawString(String(iSens+1), xisens, 0, 7);
  // sprite.setTextColor(color_FG, color_BG);
  // sprite.drawString(String(analogRead(4)),h/2,w/2);
  
  sprite.unloadFont();
  for (int i = 0; i< n_sensors; i++){

    Graph(Wind[i],0,Wmax, WCol[i], iSens==i);
    Graph(Temp[i],Tmin,Tmax, TCol[i], iSens==i);
  }
  sprite.loadFont(NotoSansMonoSCB20);
  sprite.setTextColor(color_FG, color_BG);
  sprite.drawString(String(batt_avg[0],3),w/2,h/2);
  
  sprite.unloadFont();
  lcd_PushColors(0, 0, w, h, (uint16_t*)sprite.getPointer());
}

void readButtons(){
  for (int i = 0; i<n_buttons; i++) {
    button_state[i] = digitalRead(buttons[i]) == 0;
    if (button_state[i] != button_last_state[i]) {
      if (button_state[i]) {
        button_press_millis[i] = millis();
      } else {      
        lastButton = millis();
        if ((millis() - button_press_millis[i])>1500){
          button_long_release[i] = true;
        } else {
          button_short_release[i] = true;
        }
      }
    } else {
      if ((millis() - button_press_millis[i])>1500 && button_state[i]){
        button_long_press[i] = true;
      } else {
        button_long_press[i] = false;
      }
      button_long_release[i] = false;
      button_short_release[i] = false;
    }
    button_last_state[i] = button_state[i];
  }
  if (brightness > 127){
    if (button_short_release[0]){
        zoomb++;
        if (zoomb >= max_zoom) zoomb = 0;
        zoom = zooms[zoomb];      
    } else if (button_long_press[0]){
      rescale = true;
    }
    if (button_short_release[1]){
      iSens = (iSens + 1) % n_sensors ; 
    }

  }
  if (button_long_press[1]){
      lastButton = millis() - DisplayDimmertime - DisplayTimeout -1;
    }
  if (brightness < 1 && (
    // (button_long_release[0] && button_long_press[1]) || 
    (button_long_release[1] && button_long_press[0]))){
    unsigned short intermediate_BG = color_BG;
    color_BG = color_FG;
    color_FG = intermediate_BG;
    lastButton=millis();
  }
}
void hibernate() {
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH,   ESP_PD_OPTION_OFF);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_OFF);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_OFF);
    esp_sleep_pd_config(ESP_PD_DOMAIN_XTAL,         ESP_PD_OPTION_OFF);
    
    esp_deep_sleep_start();
}


void loop() {
  float batt_local=analogRead(4); // Testing Voltmeter Calibration
  batt_local = V_Batt();
  for (int i = 0; i<3;i++){
    i_batt[i] = (i_batt[i] + 1) % n_batt[i];
    batt_avg[i] = batt_avg[i] - batt_in[i][i_batt[i]] / n_batt[i];
    batt_in[i][i_batt[i]] = batt_local;
    batt_avg[i] = batt_avg[i] + batt_in[i][i_batt[i]] / n_batt[i];

  }
  readButtons();
  brightness = min(255, max(0,(int(255.0*(1.0-(float(millis()) - lastButton - DisplayTimeout)/DisplayDimmertime)))));
  if (millis()  > interval + prevMillis){
    n++;
    counter = (counter + 1) % n_values;
    prevMillis = prevMillis + interval;
  float piseconds = float(millis()) / 1000.0 * 3.14159*2;
  float baseTemp = 20.;
  for (int i=0;i<max_zoom;i++){
    baseTemp = baseTemp + sin(piseconds/30/zooms[i])*zooms[i];
  }
  baseTemp = baseTemp+float(millis())/1000 /120;
    // (piseconds/300) * 5 - 20  + sin(piseconds/3600) * 10 + float(millis())/1000 /60;
  float baseWind = cos(piseconds/60) * 2 + 4 ;
  // baseTemp = batt_avg/100;
  Wind[0][counter] = baseWind + sin(piseconds/30) + 1;  
  Wind[1][counter] = baseWind + cos(piseconds/30) * .5 + 1;
  Wind[2][counter] = baseWind * .9 + cos(piseconds/30) * .5 + 1;
  
  // Temp[0][counter] = baseTemp;// + sin(piseconds/20) * .2;
  // Temp[1][counter] = float(analogRead(4))/100;//  + cos(piseconds/40) * .1;
  // Temp[2][counter] = baseTemp ;
    for (int i = 0; i<3;i++){
      Temp[i][counter] = batt_avg[i];
    }

  }
    yScale();
  if (brightness > 0){
    lcd_display_on();
    lcd_brightness(brightness);
    drawSprite();
  }
  else {
    lcd_display_off();
  }
  if (V_Batt()<3.5) {
      hibernate();
  }
  
}
