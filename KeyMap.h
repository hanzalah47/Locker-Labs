#pragma once
// Calibrate only the passive keypad. The eight allowed GPIOs never include
// the LCD, LED or relay. An incomplete calibration leaves the old map intact.
#include "Config.h"
#include <Arduino.h>
#include <Preferences.h>

namespace keymap4 {
constexpr int pins[] = {ROW_PINS[0],ROW_PINS[1],ROW_PINS[2],ROW_PINS[3],
                        COLUMN_PINS[0],COLUMN_PINS[1],COLUMN_PINS[2],COLUMN_PINS[3]};
struct Layout { uint8_t idx[8]; uint8_t spare; };
constexpr Layout standard = {{0,1,2,3,4,5,6,7},0};
static Layout layout = standard;
inline int rowPin(int r){ return pins[layout.idx[r]]; }
inline int colPin(int c){ return pins[layout.idx[4+c]]; }
inline void normal() {
  for (int i=0;i<4;++i) {
    pinMode(rowPin(i),INPUT);
    pinMode(colPin(i),INPUT_PULLUP);
  }
}
inline bool valid(const Layout& m) {
  int used=0;
  for (auto i:m.idx) {
    if (i>7 || (used&(1<<i))) return false;
    used |= 1<<i;
  }
  return used==255 && m.spare<=1;
}
constexpr char key[]="relay4x4v3";
inline void loadMap(Preferences& store) {
  Layout t{};
  layout=standard;
  if (PRACTICE_MODE && store.isKey(key) && store.getBytesLength(key)==sizeof(t)
      && store.getBytes(key,&t,sizeof(t))==sizeof(t) && valid(t)) layout=t;
  normal();
}
inline void describe(Print& out) {
  if(layout.spare) out.printf("FIX | R4 inferred on GPIO%d (untested). B also enters zero. C clears.\n",rowPin(3));
  out.printf("Keypad rows %d %d %d %d | columns %d %d %d %d\n",
           rowPin(0),rowPin(1),rowPin(2),rowPin(3),
           colPin(0),colPin(1),colPin(2),colPin(3));
}
inline bool save(Preferences& store,const Layout& t) {
  if (!valid(t) || !PRACTICE_MODE || store.putBytes(key,&t,sizeof(t))!=sizeof(t)) return false;
  layout=t;
  normal();
  return true;
}
struct Wizard {
  Print* port=nullptr;
  bool raw=false;
  bool full=false,fix=false;
  int pairs[16]={};
  int step=0,prev=0;
  bool armed=false;
  uint64_t changed=0, last=0, prompt=0;
};
static Wizard w;
static bool fullPassed=false;
constexpr char order[]="123456789*0#";
constexpr char fullOrder[]="123A456B789C*0#D";
inline char expected() { return (w.full ? fullOrder : order)[w.step]; }
inline void ask(uint64_t now) {
  if(w.full) {
    w.port->printf("%s %d/%d | press and release [ %c ] on the keypad (R%d C%d)\n",
                    w.fix?"FIX":"CHECK",w.step+1,w.fix?12:16,expected(),1+w.step/4,1+w.step%4);
    w.prompt=now;
    return;
  }
  w.port->printf("MAPKEYS %d/12 | press and release [ %c ] on the physical keypad\n",w.step+1,order[w.step]);
  w.prompt=now;
}
inline void begin(Print& out,uint64_t now,bool raw=false,bool full=false,bool fix=false) {
  w=Wizard{};
  fullPassed=false;
  w.port=&out;
  w.full=full; w.fix=fix;
  w.last=w.changed=now;
  for (int p:pins) pinMode(p,INPUT_PULLUP);
  if (raw) {
    w.raw=true;
    out.println("RAW | No PIN checks. Press 2, 5, 8, 0, then 2. Release each. Send STOP to exit.");
    out.println("Default pairs: 4+16, 5+16, 6+16, 11+16, 4+16 (either order).");
    w.prompt=now;
    return;
  }
  if(fix) out.println("FIX | Only the top 3 rows. Press 123A 456B 789C one key per prompt. STOP cancels.");
  else if(full) out.println("CHECK | 123A 456B 789C *0#D. Follow each prompt. STOP cancels. No PIN entry.");
  else out.println("MAPKEYS | Use only the printed keys in order, one at a time. STOP cancels.");
  ask(now);
}
inline void finish(const char* text) {
  if (w.port) w.port->println(text);
  w=Wizard{};
  normal();
}
inline int scan() {
  int result=0;
  for (int i=0;i<7;++i) {
    digitalWrite(pins[i],LOW);
    pinMode(pins[i],OUTPUT);
    digitalWrite(pins[i],LOW);
    delayMicroseconds(25);
    for(int j=i+1;j<8;++j) if (digitalRead(pins[j])==LOW)
      result = result ? -1 : (1<<i)|(1<<j);
    pinMode(pins[i],INPUT_PULLUP);
    delayMicroseconds(35);
  }
  return result;
}
inline int bitNumber(int m) {
  for(int i=0;i<8;++i) if (m==(1<<i)) return i;
  return -1;
}
// Keys 1 and 2 share R1. Deduce C1 through C3 from the first row,
// and C4 in full mode. Deduce R2 through R4 from column 1. Check all other pairs against them.
inline bool decode(const int* a,int count,Layout& t,int width=3,bool fix=false) {
  if(fix && (width!=4 || count>12)) return false;
  if(count<2) return true;
  int mask[8]={a[0]&a[1]};
  if(bitNumber(mask[0])<0) return false;
  int used=mask[0];
  for(int k=0;k<count;++k){
    int r=k/width,c=4+k%width;
    if(!r || c==4) {
      int i=!r?c:r;
      mask[i]=a[k]^mask[!r?0:4];
      if(bitNumber(mask[i])<0 || (mask[i]&used)) return false;
      used|=mask[i];
    }
    if(a[k]!=(mask[r]|mask[c])) return false;
  }
  if (count==(fix?12:4*width)) {
    // Three complete rows use seven wires. The remaining eighth pin is R4.
    if(fix) mask[3]=255^used;
    t.spare=fix?1:0;
    if(width==3) mask[7]=255^used;
    for(int i=0;i<8;++i)t.idx[i]=bitNumber(mask[i]);
    return valid(t);
  }
  return true;
}
inline void poll(Preferences& store,uint64_t now) {
  if (now-w.last>=60000) {finish("Test timed out. Map unchanged. Repeat your command to restart.");return;}
  const int sample=scan();
  if(w.raw) {
    if(sample!=w.prev) {w.prev=sample;w.changed=now;}
    if(now-w.prompt>=8000) {
      w.prompt=now;
      w.port->println(sample ? "RAW | release the key or check for a short." : "RAW | waiting for a contact. STOP exits.");
    }
    if(now-w.changed<35) return;
    if(!sample){w.armed=true;return;}
    if(!w.armed)return;
    w.armed=false;
    w.last=w.prompt=now;
    if(sample<0){w.port->println("RAW | multiple connections. Press one key.");return;}
    w.port->printf("RAW %d |",++w.step);
    for(int i=0;i<8;++i) if(sample&(1<<i)) w.port->printf(" GPIO%d",pins[i]);
    w.port->println("");
    return;
  }
  if (sample!=w.prev) {w.prev=sample;w.changed=now;}
  if (now-w.prompt>=7000) {
    w.port->println(sample ? "Release all keys. Check for a stuck connection." :
              "Waiting for a contact. If the key does nothing, check both ends of every jumper.");
    if(w.full && !sample) {
      int r=w.step/4, c=w.step%4;
      w.port->printf("No contact yet for %c. Check R%d and C%d (default pins %d and %d).\n",
                      expected(),r+1,c+1,ROW_PINS[r],COLUMN_PINS[c]);
      if(w.step==12) w.port->println("Top three rows passed. Check the bottom row wire. Send FIX to learn just the top three rows.");
      if(w.step==13) w.port->println("Star worked. If 2, 5 and 8 also work, inspect the 0 key itself.");
      w.port->println("STOP cancels. RAW lets you test individual keys.");
    }
    ask(now);
  }
  if (now-w.changed<35) return;
  if (!sample) {w.armed=true;return;}
  if (!w.armed) return;
  w.armed=false;
  if(sample<0) {w.port->println("Multiple contacts. Release all keys and try again.");return;}
  w.last=now;
  w.pairs[w.step]=sample;
  Layout t{};
  if(!decode(w.pairs,w.step+1,t,w.full?4:3,w.fix)) {
    finish("Unexpected pair. Check the printed key, then repeat the same command. Old mapping kept.");
    return;
  }
  w.port->printf("Read [ %c ] on GPIO",expected());
  for(int i=0;i<8;++i) if(sample&(1<<i)) w.port->printf(" %d",pins[i]);
  w.port->println("");
  if(++w.step<(w.full && !w.fix?16:12)) {ask(now);return;}
  if(!save(store,t)) {finish("MAPKEYS could not save mapping. Check STATUS.");return;}
  describe(*w.port);
  fullPassed=w.full;
  if(w.fix) finish("FIX PASS 12/12 | Top rows saved. B = 0, C = clear. Run KEYS to verify. Bottom row untested.");
  else if(w.full) finish("PASS 16/16 | All keypad contacts mapped and saved. Enter a booking PIN normally.");
  else finish("PASS 12/12 | PIN keys mapped and saved. A-D column inferred. Normal entry restored.");
}
}
