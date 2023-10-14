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

bool invert = false;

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
const int h = 239;
const int xlines = int(round(float(w)/float(h) * ylines/4)) * 3;
const byte max_zoom = 4;
int brightness = 255;
const int zooms[max_zoom] = {1, 2, 5, 10};
int fromBottom=fromTop+h;
const int n_values = w * (zooms[max_zoom-1]) + 1;
float Temp[n_sensors][n_values];
float Wind[n_sensors][n_values];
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
// byte brightness[8] = {10, 100, 120, 140, 180, 200, 230, 254 };


//......................fps
bool evrySecond = 0;
double lastMillis=0;
String counterStrStr;

float prevMillis;
float interval=((60.0 * 1000.0 / float(w) ));

void setup() {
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
  // pinMode(up, INPUT_PULLUP);
  // pinMode(down, INPUT_PULLUP);
  pinMode(led, OUTPUT);
  sprite.createSprite(536, 241);
  sprite.setSwapBytes(1);
  rm67162_init();  // amoled lcd initialization
  lcd_setRotation(3);
  for (int i = 0; i < n_values; i++){
    for (int j=0;j<n_sensors;j++){
      Temp[j][i] = 0;
      Wind[j][i] = 0;
    }
  }
  Serial.begin(115200);
  // zoomb = 0;
  zoom = zooms[zoomb];
  // iSens = 0;
  // drawSprite();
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
      if (Tmax-Tmin<2){
        float Tmean = (Tmax + Tmin)/2;
        Tmin = Tmean -1;
        Tmax = Tmean +1 ;
      }
    } else if (Tmin < Tminold){
      Tmax = Tmaxold - Tminold + Tmin;
    } else if (Tmax>Tmaxold){
      Tmin = Tminold - Tmaxold + Tmax;
    }

  }
  // delta_T = Tmax - Tmin;
  // Serial.println(String(Tmin)+" "+  String(Tmax));
}

void drawSprite() {
  // if (Temp[iSens][counter] > Tmax) {
  //   Tmax = Tmax +.1;
  // }
  // if (Temp[iSens][counter] < Tmin ){
  //   for (int i = 0; i<n_sensors;i++){
  //   }
  //   Tmin =Tmin-.1;

  //   // Tmean = round((Tmax + Tmin) / 2);
  //   // deltaT = (max(Tmax - Tmean, Tmean - Tmin) ) ;
  //   // deltaT = max(deltaT, mindeltaT);
  //   // // deltaT = pow(2, ceilf(log(T_steps) / log(2.)));
  //   // deltaT = ceil(deltaT);
  //   // Tmax = Tmean + deltaT;
  //   // Tmin = Tmean - deltaT;
  // }
  // if (Wind[iSens][counter] > Wmax || iSens != lastSensor){

  // for (int i = 0; i<n_sensors;i++){
  // }
  // Wmax = Wmax*1.05;
  // // Wmax = pow(2, ceilf(log(Wmax)/log(2)));
  // Wmax = ceil(Wmax);
  // }
  sprite.fillSprite(color_BG);

  //------------------------GRAPH-------------------------------
  sprite.setTextColor(color_FG, color_BG);
  sprite.loadFont(NotoSansBold15);
  sprite.setTextDatum(4);

  for (int i = 0; i < xlines; i ++) {
    x = int(round(w * (1-float(i) / xlines)));
    sprite.drawLine(x, 0, x, h, lines);
  }
  // for (int i = 1; i < ylines; i ++) {
  //   y = int(round(h * (1 - float(i) / ylines)));
  //   sprite.drawLine(0, y, w, y, lines);
  //   if (i % 2 == 0)
  //     sprite.drawString(String((Tmin + i * T_steps/ylines * 2),1)+"°C", xTxt, y);
  // }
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
  // Graph(Wind2,0,Wmax, TFT_SKYBLUE, iSens==2);
  // Graph(Temp2,Tmin,Tmax, TFT_MAGENTA, iSens==2);
  // Graph(Wind3,0,Wmax, TFT_CYAN, iSens==3);
  // Graph(Temp3,Tmin,Tmax, TFT_PURPLE, iSens==3);

  Tc = Temp[iSens][counter];
  Wc = Wind[iSens][counter];
  // if (iSens == 1) {
  // } else if (iSens == 2) {
  //   Tc = Temp2[counter];
  //   Wc = Wind2[counter];
  // } else if (iSens == 3) {
  //   Tc = Temp3[counter];
  //   Wc = Wind3[counter];
  // } 


  // sprite.drawString("-" + String(zoom*60) + "s", xTxt, h - 30);
  // sprite.drawString(String(Tmin,1)+"°C", xTxt, h-10);
  // sprite.drawString(String(Tmax,1)+"°C", xTxt, 10);
  // sprite.drawString(String(Wmax,1)+"m/s", xTxt, 30);
  // sprite.drawLine(fromLeft, fromTop, fromLeft, fromTop + h, TFT_WHITE);
  // sprite.drawLine(fromLeft, fromTop + h, fromLeft + w, fromTop + h, TFT_WHITE);

  // for (int i = 0; i < n_values-1; i++) {
  //   // if (values[i] <= 100)
  //   sprite.drawLine(fromLeft + (i * 1), fromBottom - (values[i]-3.7)/.5*100, fromLeft + ((i + 1) * 1), fromBottom - (values[i + 1]-3.7)/.5*100, TFT_RED);
  //   sprite.drawLine(fromLeft + (i * 1), fromBottom - (values[i]-3.7)/.5*100 - 1, fromLeft + ((i + 1) * 1), fromBottom - (values[i + 1]-3.7)/.5*100 - 1, TFT_RED);
  // }
  sprite.drawString(String(Tc,1)+"°C", xVal, 10);
  sprite.drawString(String(Wc,1)+"m/s", xVal, 30);
  
  sprite.unloadFont();
  // sprite.fillRect(2,194,12,40,0x6924);
  sprite.setTextDatum(0);
  sprite.setTextColor(color_FG, color_BG);
  sprite.drawString(String(iSens+1), xisens, 0, 7);
  // sprite.setTextColor(rings[3], TFT_BLACK);
  // sprite.drawString("AMOLED", 298, -2,2);

  // sprite.setTextColor(rings[3], TFT_BLACK);
  sprite.loadFont(NotoSansMonoSCB20);
  // sprite.drawString("FPS: "+String(fps), 10, 56);
  sprite.setTextColor(TFT_CYAN, color_BG);
  
  sprite.drawString(battery, xisens, h-20);
  // sprite.drawString("Br", fromLeft-26, 222);
  sprite.unloadFont();
  // sprite.invertDisplay(invert);
  for (int i = 0; i< n_sensors; i++){

    Graph(Wind[i],0,Wmax, WCol[i], iSens==i);
    Graph(Temp[i],Tmin,Tmax, TCol[i], iSens==i);
  }
  //.......................END OF GRAPH DRAW-------------------------


  //-----------------------RINGS----------------------------------------
  // sprite.setTextColor(TFT_WHITE, gray);
  // for (int i = 0; i < 4; i++) {
  //   sprite.fillSmoothRoundRect(fromLeft + (i * 90), fromTop + h + 30, 80, 80, 6, gray, TFT_BLACK);
  //   sprite.drawSmoothArc(fromLeft + (i * 90) + 40, fromTop + h + 70, 33, 32, 45, 315, 0x21C9, gray);
  //   sprite.drawSmoothArc(fromLeft + (i * 90) + 40, fromTop + h + 70, 33, 32, 45, map(ringsD[i], 0, 100, 46, 315), rings[i], gray);
  //   sprite.loadFont(NotoSansBold15);
  //   sprite.drawString(lbl[i], fromLeft + (i * 90) + 40, fromTop + h + 100);
  //   sprite.unloadFont();
  //   sprite.loadFont(NotoSansMonoSCB20);
  //   sprite.drawString(String(ringsD[i]), fromLeft + (i * 90) + 40, fromTop + h + 70);
  //   sprite.unloadFont();
  // }



  // sprite.pushImage(20, 90, 120, 154, animation[aniFrame]);

//   for(int i=0;i<bright+1;i++)
//   sprite.fillRect(fromLeft-24,214-(i*7),15,4,rings[2]);

//  if(ledON)
//   sprite.fillRoundRect(fromLeft-24,0,18,30,4,0x32E9);

  lcd_PushColors(0, 0, 536, 240, (uint16_t*)sprite.getPointer());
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
        // zoomb == (zoomb + 1) % max_zoom;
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
    // invert = not invert;
    unsigned short intermediate_BG = color_BG;
    color_BG = color_FG;
    color_FG = intermediate_BG;
    Serial.println("Invert: "+String(invert));
    lastButton=millis();
    // if (invert) {
    //   color_BG = TFT_WHITE;
    //   color_FG = TFT_BLACK;
    // } else {
    //   color_BG = TFT_BLACK;
    //   color_FG = TFT_WHITE;
    // }
  }
//   if (digitalRead(up) == 1) {
//     if (deb == 0) {
//       deb = 1;
//       // zoomb == (zoomb + 1) % max_zoom;
//       if (brightness > 127) {
//         zoomb++;
//         // zoomb == (zoomb + 1) % max_zoom;
//         if (zoomb >= max_zoom) zoomb = 0;
//         zoom = zooms[zoomb];
//       }
//       lastButton = millis();
//       // brightness=255;
//     }
//   } else deb = 0;

//   if (digitalRead(down) == 1) {
//     if (deb2 == 0) {
//       deb2 = 1;
//       if (brightness > 127) {
//       }
//       lastButton = millis();
//       // lcd_brightness(200);
//     }
//   } else deb2 = 0;
}


void loop() {
  readButtons();
  // if ((millis() - lastButton )>DisplayTimeout) {
  //   brightness = min(255, max(0,(int(255.0*(1.0-(float(millis()) - lastButton - DisplayTimeout)/DisplayDimmertime)))));
  //   // lcd_brightness(brightness);
  //   Serial.println("Dimming");
  // }
    brightness = min(255, max(0,(int(255.0*(1.0-(float(millis()) - lastButton - DisplayTimeout)/DisplayDimmertime)))));
  // 
  if (millis()  > interval + prevMillis){
    n++;
  // Serial.println(String(zoom));
  // Serial.println(String(interval));
    counter = (counter + 1) % n_values;
    prevMillis = prevMillis + interval;
  batteryVoltage  = ((analogRead(4) * 2 * 3.3 * 10000) / 4096)/10000;
  battery=String(batteryVoltage,2)+"V";
  float piseconds = float(millis()) / 1000.0 * 3.14159*2;
  float baseTemp = 20.;
  for (int i=0;i<max_zoom;i++){
    baseTemp = baseTemp + sin(piseconds/30/zooms[i])*zooms[i];
  }
  baseTemp = baseTemp+float(millis())/1000 /120;
    // (piseconds/300) * 5 - 20  + sin(piseconds/3600) * 10 + float(millis())/1000 /60;
  float baseWind = cos(piseconds/60) * 2 + 4 ;
  Wind[0][counter] = baseWind + sin(piseconds/30) + 1;  
  Wind[1][counter] = baseWind + cos(piseconds/30) * .5 + 1;
  Wind[2][counter] = baseWind * .9 + cos(piseconds/30) * .5 + 1;

  Temp[0][counter] = baseTemp + sin(piseconds/20) * .2;
  Temp[1][counter] = baseTemp  + cos(piseconds/40) * .1;
  Temp[2][counter] = baseTemp ;
  }
  if (brightness > 0){
    yScale();
    lcd_display_on();
    lcd_brightness(brightness);
    drawSprite();
  }
  else {
    lcd_display_off();
  }

  
}
