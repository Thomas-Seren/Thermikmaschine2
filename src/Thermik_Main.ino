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

#define DEF_U_warning 3.8
#define DEF_U_low 3.7
#define DEF_U_hibernate 3.9

#define DEF_x_lines 12
#define DEF_AMOLED_width 536
#define DEF_AMOLED_height 240

#define DEF_x_TXT 50
#define DEF_x_Sensor 180
#define DEF_x_Values 240

#define DEF_n_sensors 3

#define DEF_mindeltaT 0.1


int x, y;
int n = -1;

//graph variables
int brightness = 255;
const int zooms[] = {1, 2, 5, 10, 20};
const int max_zoom = sizeof(zooms) / sizeof(zooms[0]);
const int n_values = DEF_AMOLED_width * (zooms[max_zoom-1]) + 1;
float Temp[DEF_n_sensors][n_values];
float Wind[DEF_n_sensors][n_values];
// const int n_batt[3]={1000,500,100};
// int i_batt[3]={0,0,0};
// float batt_in[3][2000]={};
// float batt_avg[3]={} ;
const unsigned short TCol[] = { TFT_RED, TFT_MAGENTA, 0xF810, };
const unsigned short WCol[] = { TFT_BLUE, TFT_CYAN, 0x451F, };
unsigned short color_FG = TFT_WHITE;
unsigned short color_BG = TFT_BLACK;

float Tmax=2;
float Tmin=0;
float Wmax=2;
float Wmin=0;
float Tc=0;
float Wc=0;
float T_steps = 0;
int counter = 0;
int lastButton = 0;
int DisplayTimeout = 120*1000;
int DisplayDimmertime = 15*1000;



bool rescale = false;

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

#define led 38

byte zoomb = 0;
int zoom;
byte iSens = 0;
byte lastSensor = DEF_n_sensors;

float xgridpos = 0;
float xgriddelta = float(DEF_AMOLED_width) / float(DEF_x_lines);




float prevMillis;
float interval=((60.0 * 1000.0 / float(DEF_AMOLED_width) ));

void setup() {
  Serial.begin(115200);
  delay(1000);
  // float battsetup = V_Batt();
  //   for (int j = 0; j<3; j++){
  //     batt_avg[j] = battsetup;
  // for (int i = 0; i<n_batt[0]; i++) {
  //     batt_in[j][i] = battsetup;
  //   }
  // }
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
  sprite.createSprite(DEF_AMOLED_width, DEF_AMOLED_height);
  sprite.setSwapBytes(1);
  rm67162_init();  // amoled lcd initialization
  lcd_setRotation(3);
  for (int i = 0; i < n_values; i++){
    for (int j=0;j<DEF_n_sensors;j++){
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
  for (int i = 0; i > -min(DEF_AMOLED_width,n/zoom); i = i - delta_i) {
    int k0 = ((i* zoom + counter - zoom) + n_values*zoom ) % n_values ;
    int k1 = ((i* zoom + counter) + n_values*zoom) % n_values ;
    int j = i + DEF_AMOLED_width;
    for (int p = -width; p<width+1; p++){
      sprite.drawLine(j, DEF_AMOLED_height * (1 - (values[k0]-minV)/deltaV) + p, j + 1, DEF_AMOLED_height * (1 - (values[k1]-minV)/deltaV) + p, color);
    }
  }

} 

float getMax(float values[n_values]){
  float maxval = -999;
  for (int i = 0; i > -min(DEF_AMOLED_width,n/zoom); i--) {
    int k0 = ((i* zoom + counter - zoom) + n_values*zoom ) % n_values ;
    maxval = max(maxval, values[k0]);
  }
  return maxval;
}

float getMin(float values[n_values]){
  float minval = 9999;
  for (int i = 0; i > -min(DEF_AMOLED_width,n/zoom); i--) {
    int k0 = ((i* zoom + counter - zoom) + n_values*zoom ) % n_values ;
    minval = min(minval, values[k0]);
  }
  return minval;
}

void yScale() {
  
  if (rescale){
    Tmax = -9999;
    Tmin = 9999;
    Wmax = -9999;
    Wmin = 9999;
    lastSensor = iSens;
    rescale = false;
    for (int i = 0; i<DEF_n_sensors;i++){
      Tmax = max(Tmax, getMax(Temp[i]));
      Tmin = min(Tmin, getMin(Temp[i]));
      Wmax = max(Wmax, getMax(Wind[i]));
      Wmin = min(Wmin, getMin(Wind[i]));
    }

  } else {
    float Tmaxold = Tmax;
    float Tminold = Tmin;
    for (int i=0;i<DEF_n_sensors;i++){
      Tmax = max(Tmax, Temp[i][counter]);
      Tmin = min(Tmin, Temp[i][counter]);
      Wmax = max(Wmax, Wind[i][counter]);
      Wmin = min(Wmin, Wind[i][counter]);
    }
    if (Tmin < Tminold && Tmax > Tmaxold){
      if (Temp[iSens][counter] < Tminold){     
         Tmax = Tmaxold - Tminold + Tmin;
      } else if (Temp[iSens][counter] > Tmaxold){
      Tmin = Tminold - Tmaxold + Tmax;
      }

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
  sprite.setTextDatum(ML_DATUM);

  for (int i = 0; i < DEF_x_lines; i ++) {
    x = int(round((DEF_AMOLED_width * (1-float(i) / DEF_x_lines)-xgridpos)));
    sprite.drawLine(x, 0, x, DEF_AMOLED_height, lines);
  }
  float Trange = Tmax-Tmin;
  if (Trange >= 2){
    T_steps = pow(2, ceilf(log( Trange/10))/log(2.));
  } else if (Trange > 1){
    T_steps = 0.2;
    } else {
      T_steps=0.1;
      }

  float T_lb = T_steps * ceil(Tmin / T_steps);
  float T_ub = T_steps * ceil(Tmax / T_steps);
  float last_y = DEF_AMOLED_height+20;
  for (float T = T_lb; T < T_ub; T = T + T_steps){
    y = int(round(DEF_AMOLED_height * (1- (T-Tmin)/(Tmax-Tmin))));
    sprite.drawLine(0, y, DEF_AMOLED_width, y, lines);
    if (y<last_y){
      last_y = y-30;
      y = max(y, 7);
      y = min(y, DEF_AMOLED_height-7);
      sprite.drawString(String((T),1)+"°C  "+String((T-Tmin)/(Tmax-Tmin)*Wmax,1)+"m/s", 0, y);
      // sprite.drawString(,80, y);
    }

  }
  sprite.setTextDatum(BC_DATUM);
  for (int i = 1; i<4; i++) {
    x = int(round(DEF_AMOLED_width*(1-float(i)/4)));
    sprite.drawString("-" + String((zoom * 15 * i)) + "s", x, DEF_AMOLED_height);
  }

  if (V_Batt() < DEF_U_warning) {
    sprite.setTextColor(TFT_ORANGE, color_BG);

  } else if (V_Batt() < DEF_U_low) {
    sprite.setTextColor(TFT_RED, color_BG);

  }
  Tc = Temp[iSens][counter];
  Wc = Wind[iSens][counter];
  // sprite.loadFont(Latin_Hiragana_24);
  sprite.setTextDatum(TL_DATUM);
  sprite.drawString(String(iSens+1)+": "+String(Tc,1)+"°C  "+String(Wc,1)+"m/s", DEF_x_Values, 0);
  sprite.setTextDatum(BC_DATUM);
  sprite.drawString(BattString(), DEF_x_Sensor, DEF_AMOLED_height);
  
  // sprite.unloadFont();
  // sprite.setTextDatum(0);
  // sprite.setTextColor(color_FG, color_BG);
  // sprite.drawString(String(iSens+1), DEF_x_Sensor, 0, 7);
  // sprite.setTextColor(color_FG, color_BG);
  // sprite.drawString(String(analogRead(4)),DEF_AMOLED_height/2,DEF_AMOLED_width/2);
  
  sprite.unloadFont();
  for (int i = 0; i< DEF_n_sensors; i++){

    Graph(Wind[i],0,Wmax, WCol[i], iSens==i);
    Graph(Temp[i],Tmin,Tmax, TCol[i], iSens==i);
  }
  // sprite.loadFont(NotoSansMonoSCB20);
  // sprite.setTextColor(color_FG, color_BG);
  // sprite.drawString(String(batt_avg[0],3),DEF_AMOLED_width/2,DEF_AMOLED_height/2);
  
  sprite.unloadFont();
  lcd_PushColors(0, 0, DEF_AMOLED_width, DEF_AMOLED_height, (uint16_t*)sprite.getPointer());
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
      iSens = (iSens + 1) % DEF_n_sensors ; 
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
  // float batt_local=analogRead(4); // Testing Voltmeter Calibration
  // batt_local = V_Batt();
  // for (int i = 0; i<3;i++){
  //   i_batt[i] = (i_batt[i] + 1) % n_batt[i];
  //   batt_avg[i] = batt_avg[i] - batt_in[i][i_batt[i]] / n_batt[i];
  //   batt_in[i][i_batt[i]] = batt_local;
  //   batt_avg[i] = batt_avg[i] + batt_local / n_batt[i];

  // }
  readButtons();
  brightness = min(255, max(0,(int(255.0*(1.0-(float(millis()) - lastButton - DisplayTimeout)/DisplayDimmertime)))));
  if (millis()  > interval + prevMillis){
    xgridpos = fmod(xgridpos + 1.0/zoom, xgriddelta);
    n++;
    counter = (counter + 1) % n_values;
    prevMillis = prevMillis + interval;
  float piseconds = float(millis()) / 1000.0 * 3.14159*2;
  float baseTemp = 20.;
  for (int i=0;i<max_zoom;i++){
    baseTemp = baseTemp + sin(piseconds/30/zooms[i])*zooms[i]/50;
  }
  baseTemp = baseTemp+sin(piseconds/3600) * 10;
    // (piseconds/300) * 5 - 20  + sin(piseconds/3600) * 10 + float(millis())/1000 /60;
  float baseWind = -cos(piseconds/1200) * 2 + 2;
  // baseTemp = batt_avg/100;
  Wind[0][counter] = baseWind - cos(piseconds/30) + 1;  
  Wind[1][counter] = baseWind + cos(piseconds/30) * .5 + 1;
  Wind[2][counter] = baseWind * .9 - cos(piseconds/30) * .5 + 1;
  
  Temp[0][counter] = baseTemp + sin(piseconds/20) * .2;
  Temp[1][counter] = baseTemp  + cos(piseconds/40) * .1;
  Temp[2][counter] = baseTemp ;
    // for (int i = 0; i<3;i++){
    //   Temp[i][counter] = batt_avg[i];
    // }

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
  if (V_Batt()<DEF_U_hibernate) {
      hibernate();
  }
  
}
