#pragma once
#include <Arduino.h>
// Stable module order: SYSTEM METEO NETWORK APRS SENSOR HA RADIO POWER.
// Future locales add a code, validation and a dictionary column; existing codes never change.
enum class UiLang : uint8_t { EN, PL };
static char localeConfig[10]="eiiiiiiii";
static UiLang uiLang=UiLang::EN;
static bool localeValid(const String& v){
 if(v.length()!=9||(v[0]!='e'&&v[0]!='p'))return false;
 for(int i=1;i<9;i++)if(v[i]!='i'&&v[i]!='e'&&v[i]!='p')return false;
 return true;
}
static UiLang globalLang(){return localeConfig[0]=='p'?UiLang::PL:UiLang::EN;}
static UiLang moduleLang(unsigned i){if(i>=8||localeConfig[i+1]=='i')return globalLang();return localeConfig[i+1]=='p'?UiLang::PL:UiLang::EN;}
static const char* tr(const char* key){
 if(uiLang==UiLang::EN)return key;
 static const struct {const char* en;const char* pl;} entries[]={
  {"SYSTEM","SYSTEM"},
  {"METEO","METEO"},
  {"NETWORK","SIEC"},
  {"APRS","APRS"},
  {"SENSOR","CZUJNIKI"},
  {"HA","HA"},
  {"RADIO","RADIO"},
  {"POWER","ZASILANIE"},
  {"Device status","Stan urzadzenia"},
  {"Weather","Pogoda"},
  {"Connectivity","Polaczenie"},
  {"Station monitor","Monitor stacji"},
  {"Local sensors","Czujniki lokalne"},
  {"Home Assistant","Home Assistant"},
  {"Amateur radio","Krotkofalarstwo"},
  {"Battery","Akumulator"},
  {"Wi-Fi: ONLINE","Wi-Fi: POLACZONO"},
  {"Wi-Fi: OFFLINE","Wi-Fi: BRAK SIECI"},
  {"BAT ","AKU "},
  {"READY","GOTOWY"},
  {"ONLINE","POLACZONO"},
  {"OFFLINE","BRAK SIECI"},
  {"LIVE","NA ZYWO"},
  {"PLANNED","PLANOWANY"},
  {"CAR","AUTO"},
  {"BIKE","ROWER"},
  {"RUN","BIEG"},
  {"JOG","TRUCHT"},
  {"TRUCK","CIEZAR."},
  {"VAN","BUS"},
  {"OTHER","INNE"},
  {"RADAR","RADAR"},
  {"TRACKERS","TRACKERY"},
  {"STATIONS","STACJE"},
  {"APRS-IS LIVE","APRS-IS AKTYWNY"},
  {"APRS OFFLINE","APRS OFFLINE"},
  {"NEXT","DALEJ"},
  {"Configure Wi-Fi in SYSTEM > SETUP","Ustaw Wi-Fi: SYSTEM > SETUP"},
  {"Set APRS login in SYSTEM > SETUP","Ustaw znak APRS: SYSTEM > SETUP"},
  {" local | age <= 30 min"," lokalnych | wiek <= 30 min"},
  {"NEAREST STATIONS","NAJBLIZSZE STACJE"},
  {"No fresh mobile stations","Brak aktualnych stacji mobilnych"},
  {"Awaiting connection","Oczekiwanie na polaczenie"},
  {"Not set","Nie ustawiono"},
  {"Speed ","Predkosc "},
  {"  Age ","  Wiek "},
  {"Waiting for fresh position","Oczekiwanie na aktualna pozycje"},
  {"No fresh local stations","Brak aktualnych stacji lokalnych"},
  {"Position expired / no fresh data","Pozycja nieaktualna / brak danych"},
  {"Distance / bearing","Dystans / azymut"},
  {"Speed / course","Predkosc / kurs"},
  {"Altitude / age","Wysokosc / wiek"},
  {"Position","Pozycja"},
  {"Firmware","Firmware"},
  {"Device","Urzadzenie"},
  {"Uptime","Czas pracy"},
  {"Free heap","Wolny RAM"},
  {"SETUP","SETUP"},
  {"Connected","Polaczono"},
  {"Offline","Brak sieci"},
  {"Not connected","Nie polaczono"},
  {"Battery level","Naladowanie"},
  {"Refresh for current reading","Odswiez, aby odczytac stan"},
  {"MODULE IN DEVELOPMENT","MODUL W PRZYGOTOWANIU"},
  {"No live data available yet.","Brak danych na zywo."},
  {"Use HOME to return to dashboard.","PULPIT: powrot do menu."},
  {"SHARED SETUP","USTAWIENIA WSPOLNE"},
  {"Connect phone / PC to this temporary Wi-Fi:","Polacz telefon / PC z tymczasowym Wi-Fi:"},
  {"Wi-Fi network","Siec Wi-Fi"},
  {"Password","Haslo"},
  {"Open browser","Otworz przegladarke"},
  {"Closes after 5 minutes. HOME cancels.","Limit 5 minut. ANULUJ zamyka."},
  {"CANCEL","ANULUJ"},
  {"HOME","PULPIT"},
  {"Tap a module","Wybierz modul"},
  {"ROTATE","OBROC"},
  {"REFRESH","ODSWIEZ"},
  {"Rotation not saved","Nie zapisano obrotu"},
  {"Use your existing Wi-Fi connection","Pozostan w swojej sieci Wi-Fi"},
  {"Login","Uzytkownik"},
  {"HOME closes this screen only","HOME zamyka tylko ten ekran"},
  {"FILES","PLIKI"},
  {"FOLDERS","KATALOGI"},
  {"TOTAL","RAZEM"},
  {"FILE INFO","INFORMACJE O PLIKU"},
  {"Type","Typ"},
  {"Bytes","Bajty"},
  {"Opening in viewer: planned","Otwieranie pliku: w przygotowaniu"},
  {"BACK","WROC"},
  {"UP","WYZEJ"},
  {"SORT","SORTUJ"},
  {"NAME","NAZWA"},
  {"TYPE","TYP"},
  {"SIZE","ROZMIAR"},
  {"PREV","WSTECZ"},
  {"Empty directory","Pusty katalog"},
  {"SD not mounted","Karta SD odmontowana"},
  {"Directory unavailable","Katalog niedostepny"},
  {"SCAN LIMITED: 512 entries / invalid names","LIMIT SKANOWANIA: 512 / niepoprawne nazwy"},
  {"E","W"},
  {"W","Z"}
 };
 for(const auto& e:entries)if(!strcmp(key,e.en))return e.pl;
 return key;
}
// Full UTF-8 for HTML; e-ink uses ASCII fallback until a Latin Extended font is verified.
static const char* webTr(const char* en,const char* pl){return globalLang()==UiLang::PL?pl:en;}
