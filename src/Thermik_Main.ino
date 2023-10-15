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
#define DEF_batt_IO 4

#define DEF_U_warning 4.0
#define DEF_U_low 3.95
#define DEF_U_hibernate 3.9
#define DEF_t_hibernate 120 //min

#define DEF_x_lines 12
#define DEF_AMOLED_width 536
#define DEF_AMOLED_height 240

#define DEF_x_TXT 50
#define DEF_x_Sensor 180
#define DEF_x_Values 240

#define DEF_n_sensors 3

#define DEF_mindeltaT 0.1

#define DEF_n_Batt_average 50

#define debug_flag false
#define debug_n_values 500
#define debug_IO_port DEF_batt_IO

float debug_values[debug_n_values] = {};
float debug_average = 0;


int x, y;
int n = -1;
unsigned long i_cont = 0;
unsigned long now = 0;

//graph variables
const int zooms[] = {1, 2, 5, 10, 20};
const int max_zoom = sizeof(zooms) / sizeof(zooms[0]);
const int n_values = DEF_AMOLED_width * (zooms[max_zoom-1]) + 1;
float Temp[DEF_n_sensors][n_values];
float Wind[DEF_n_sensors][n_values];
// const int n_batt[3]={1000,500,100};
// int i_batt[3]={0,0,0};
// float batt_in[3][2000]={};
// float batt_avg[3]={} ;
float batt_avg=0;
float batt_values[DEF_n_Batt_average] = {};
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
int brightness = 255;
bool DisplayOn = true;
bool lastDisplayOn = true;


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
unsigned long lastmillis=0;
unsigned long lastcounter=0;
byte min_frametime = byte(floor(interval));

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
    button_press_millis[i] = now;
    button_release_millis[i] = now;
    button_long_release[i] = false;
    button_long_press[i] = false;
    button_short_release[i] = false;
  }
  batt_avg = V_Batt();
  for (int i = 0; i<DEF_n_Batt_average; i++){
    batt_values[i] = batt_avg;
  }
  if (debug_flag) {
    debug_average = float(analogRead(debug_IO_port));
    for (int i=0; i<debug_n_values; i++){
      debug_values[i] = debug_average;
    }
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
  return ((float(analogRead(DEF_batt_IO)) - DEF_A0) / (DEF_A1- DEF_A0) * (DEF_U1-DEF_U0) + DEF_U0);
}
String BattString(){
  return String(batt_avg,2) +"V";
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
      sprite.drawString(String((T),1)+"°C  "+String((T-Tmin)/(Tmax-Tmin)*(Wmax-Wmin)+Wmin,1)+"m/s", 0, y);
      // sprite.drawString(,80, y);
    }

  }
  sprite.setTextDatum(BC_DATUM);
  for (int i = 1; i<4; i++) {
    x = int(round(DEF_AMOLED_width*(1-float(i)/4)));
    sprite.drawString("-" + String((zoom * 15 * i)) + "s", x, DEF_AMOLED_height);
  }
  Tc = Temp[iSens][counter];
  Wc = Wind[iSens][counter];
  // sprite.loadFont(Latin_Hiragana_24);
  sprite.setTextDatum(TC_DATUM);
  sprite.drawString(String(iSens+1)+": "+String(Tc,1)+"°C  "+String(Wc,1)+"m/s", DEF_AMOLED_width/2, 0);
  sprite.setTextDatum(BC_DATUM);

  if (batt_avg < DEF_U_low) {
    sprite.setTextColor(TFT_RED, color_BG);

  } else if (batt_avg < DEF_U_warning) {
    sprite.setTextColor(TFT_ORANGE, color_BG);

  }
  sprite.drawString(BattString(), DEF_x_Sensor, DEF_AMOLED_height);
  
  // sprite.unloadFont();
  // sprite.setTextDatum(0);
  // sprite.setTextColor(color_FG, color_BG);
  // sprite.drawString(String(iSens+1), DEF_x_Sensor, 0, 7);
  // sprite.setTextColor(color_FG, color_BG);
  // sprite.drawString(String(analogRead(4)),DEF_AMOLED_height/2,DEF_AMOLED_width/2);
  
  sprite.unloadFont();
  for (int i = 0; i< DEF_n_sensors; i++){

    Graph(Wind[i],Wmin,Wmax, WCol[i], iSens==i);
    Graph(Temp[i],Tmin,Tmax, TCol[i], iSens==i);
  }
  // sprite.loadFont(NotoSansMonoSCB20);
  // sprite.setTextColor(color_FG, color_BG);
  // sprite.drawString(String(batt_avg[0],3),DEF_AMOLED_width/2,DEF_AMOLED_height/2);
  
  sprite.unloadFont();
  if (debug_flag){
    sprite.loadFont(Latin_Hiragana_24);
    sprite.setTextDatum(CC_DATUM);
    sprite.drawString(String(debug_average,3),DEF_AMOLED_width/2, DEF_AMOLED_height/2);
  }
  lcd_PushColors(0, 0, DEF_AMOLED_width, DEF_AMOLED_height, (uint16_t*)sprite.getPointer());
}

void readButtons(){
  for (int i = 0; i<n_buttons; i++) {
    button_state[i] = digitalRead(buttons[i]) == 0;
    if (button_state[i] != button_last_state[i]) {
      if (button_state[i]) {
        button_press_millis[i] = now;
      } else {      
        lastButton = now;
        if ((now - button_press_millis[i])>1500){
          button_long_release[i] = true;
        } else {
          button_short_release[i] = true;
        }
      }
    } else {
      if ((now - button_press_millis[i])>1500 && button_state[i]){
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
      lastButton = now - DisplayDimmertime - DisplayTimeout -1;
    }
  if (brightness < 1 && (
    // (button_long_release[0] && button_long_press[1]) || 
    (button_long_release[1] && button_long_press[0]))){
    unsigned short intermediate_BG = color_BG;
    color_BG = color_FG;
    color_FG = intermediate_BG;
    lastButton=now;
  }
}
void hibernate() {
  
  sprite.fillSprite(color_BG);

  sprite.setTextColor(color_FG, color_BG);
  sprite.loadFont(NotoSansBold15);
  sprite.setTextDatum(CC_DATUM);
  sprite.drawString("Going to Sleep",DEF_AMOLED_width/2, DEF_AMOLED_height/2);
  sprite.unloadFont();
  lcd_PushColors(0, 0, DEF_AMOLED_width, DEF_AMOLED_height, (uint16_t*)sprite.getPointer());
  delay(3000);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH,   ESP_PD_OPTION_OFF);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_OFF);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_OFF);
  esp_sleep_pd_config(ESP_PD_DOMAIN_XTAL,         ESP_PD_OPTION_OFF);
  
  esp_deep_sleep_start();
}

void V_Batt_avg(){
  batt_avg = batt_avg - batt_values[i_cont % DEF_n_Batt_average]/DEF_n_Batt_average;
  batt_values[i_cont % DEF_n_Batt_average] = V_Batt();
  batt_avg = batt_avg + batt_values[i_cont % DEF_n_Batt_average]/DEF_n_Batt_average;
}


void loop() {
  now = millis();
  i_cont++;
  if ((now-lastmillis) >= 1000){
    Serial.println(String(1000.0*float(i_cont-lastcounter)/(now-lastmillis))+"fps");
    lastmillis = now;
    lastcounter = i_cont;
  }
  V_Batt_avg();
  readButtons();
  brightness = min(255, max(0,(int(255.0*(1.0-(float(now) - lastButton - DisplayTimeout)/DisplayDimmertime)))));
  if (now  > interval + prevMillis){
    xgridpos = fmod(xgridpos + 1.0/zoom, xgriddelta);
    n++;
    counter = (counter + 1) % n_values;
    prevMillis = prevMillis + interval;
  float piseconds = float(now) / 1000.0 * 3.14159*2;
  float baseTemp = 20.;
  for (int i=0;i<max_zoom;i++){
    baseTemp = baseTemp + sin(piseconds/30/zooms[i])*zooms[i]/50;
  }
  baseTemp = baseTemp+sin(piseconds/3600) * 10;
  float baseWind = -cos(piseconds/1200) * 2 + 2;
  Wind[0][counter] = baseWind - cos(piseconds/30) + 1;  
  Wind[1][counter] = baseWind + cos(piseconds/30) * .5 + 1;
  Wind[2][counter] = baseWind * .9 - cos(piseconds/30) * .5 + 1;
  
  Temp[0][counter] = baseTemp + sin(piseconds/20) * .2;
  Temp[1][counter] = baseTemp  + cos(piseconds/40) * .1;
  Temp[2][counter] = baseTemp ;

  }
  if (debug_flag){
    debug_average = debug_average - float(debug_values[i_cont % debug_n_values])/debug_n_values;
    debug_values[i_cont % debug_n_values] = analogRead(debug_IO_port);
    debug_average = debug_average + float(debug_values[i_cont % debug_n_values])/debug_n_values;
    for (int i = 0; i<DEF_n_sensors;i++){
      Temp[i][counter] = debug_average;
    }
  }
    yScale();
  if (batt_avg<DEF_U_hibernate || (now-lastButton >  (DEF_t_hibernate * 60* 1000))) {
      hibernate();
  }
  if (brightness > 0){
    DisplayOn = true;
    lcd_display_on();
    lcd_brightness(brightness);
    drawSprite();
  }
  else {
    DisplayOn=false;
  }
  if (DisplayOn!=lastDisplayOn){
    lastDisplayOn=DisplayOn;
    if (not DisplayOn){
      lcd_display_off();}
  }
  // float delayf = min_frametime + now - millis() - float(micros() % 1000) / 1000
  // float delaymilli = 
  delay(min_frametime + now - millis());
}
