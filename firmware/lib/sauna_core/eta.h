#pragma once
#include <math.h>
#include <stdint.h>

// Lernende Schätzung "bis bereit" (vorgeheizt und bei Feucht auch feucht). Rein, ohne Arduino.
// Modell: Sekunden je Kelvin bzw. je Prozentpunkt, gemessen vom Programmstart bis zum ersten Erreichen des Ziels.
// Drei Werte, weil Ofen allein und Ofen mit Verdampfer verschieden schnell heizen: 0 Temperatur ohne Feuchte, 1 Temperatur mit Feuchte, 2 Feuchte.
// Jeder abgeschlossene Lauf verbessert die Werte (gleitender Mittelwert, neuere Läufe zählen mehr); während des Laufs
// mischt die Schätzung die gemessene Rate dazu, je weiter der Lauf ist. Ohne Vorwissen und ohne messbaren Anstieg gibt es keine Schätzung.
namespace sauna {

struct EtaModel {
  float sek[3] = {0, 0, 0};     // Sekunden je Einheit, 0 = noch nichts gelernt
  uint16_t n[3] = {0, 0, 0};    // Anzahl gelernter Läufe je Wert

  static constexpr float MIN_SPANNE = 8.0f;        // kleinere Sprünge (Sauna schon warm) werden nicht gelernt
  static constexpr float MIN_SEK = 1.0f, MAX_SEK = 900.0f;   // plausible Spanne je Einheit
  static constexpr uint16_t GUT_AB = 3;            // ab so vielen Läufen nicht mehr "grob"

  void learn(int i, float stufeSek, float spanne) {
    if (i < 0 || i > 2 || !(spanne >= MIN_SPANNE) || !(stufeSek > 0)) return;
    float sample = stufeSek / spanne;
    if (!(sample >= MIN_SEK && sample <= MAX_SEK)) return;
    if (n[i] < 0xFFFF) n[i]++;
    float a = n[i] <= 1 ? 1.0f : fmaxf(1.0f / n[i], 0.25f);   // neuere Läufe zählen mehr (Jahreszeit, Ofenalter)
    sek[i] = sek[i] > 0 ? sek[i] + a * (sample - sek[i]) : sample;
  }
};

// Sekunden bis zum Ziel für eine Größe. NAN: noch keine Aussage möglich. 0: erreicht.
// vorwissen: gelernte Sekunden je Einheit (0 = keins); elapsedS: Zeit seit Programmstart.
inline float etaTeil(float ist, float start, float soll, float elapsedS, float vorwissen) {
  if (isnan(ist)) return NAN;
  if (ist >= soll) return 0;
  float rate = vorwissen;
  float geschafft = isnan(start) ? 0.0f : ist - start;
  if (geschafft >= 3.0f && elapsedS >= 60.0f) {
    float gemessen = elapsedS / geschafft;
    float anteil = fminf(1.0f, 2.0f * geschafft / fmaxf(soll - start, 1.0f));   // zur Hälfte geschafft: nur noch Messung
    rate = vorwissen > 0 ? vorwissen * (1.0f - anteil) + gemessen * anteil : gemessen;
  }
  return rate > 0 ? (soll - ist) * rate : NAN;
}

// --- Heizmodell (Vorhersage "bereit ca. hh:mm") ---
// Temperatur: zwei Verzögerungsglieder in Reihe (Steine/Ofen, dann Luft/Fühler): kein sofort linearer Anstieg, S-förmiger Anlauf.
//   Ts' = (Th - Ts)/tauS mit Th = T_REF + D (Ofen-Schaltbit an), T' = (Ts - T)/tauA; die LE regelt auf Soll, T wird dort gedeckelt.
// Feuchte: Verdampfer-Schaltbit an, das Wasser muss erst sieden (tSiede), dann steigt der Dampfdruck e (hPa) zu eInf: e' = (eInf - e)/tauV.
//   Relative Feuchte = e / Sättigungsdruck(T) (Magnus): bei steigender Temperatur sinkt sie bei gleichem e.
// Heiß (Index 0): Fit an einen Heißlauf (InfluxDB, 18 -> 90 °C, bereit nach 57 min, RMSE 0,8 K; ein Lauf).
// Feucht (Index 1) und Feuchte-Parameter sind noch TESTWERTE aus zwei Angaben des Nutzers: Heiß 20 -> 90 °C in 55 min, Feucht 20 -> 55 °C und 75 % in 35 min
// (Start 40 % rF, Sieden nach 10 min angenommen). Echte Parameter kommen aus der Auswertung der Läufe.
struct HeizModell {
  float D[2] = {102.0f, 250.0f};            // Gleichgewichtsabstand über T_REF in K, je Art (0 Heiß, 1 Feucht)
  float tauS[2] = {2780.0f, 12324.1f};      // Zeitkonstante Steine in s
  float tauA[2] = {288.0f, 240.0f};         // Verzögerung Luft/Fühler in s
  float tSiede = 600.0f;                    // s von Verdampfer ein bis zum Dampf
  float eInf = 250.0f;                      // hPa, Endwert des Dampfdrucks
  float tauV = 2490.0f;                     // s
  static constexpr float T_REF = 20.0f;
  bool valid() const {
    for (int i = 0; i < 2; i++) if (!(D[i] > 20 && D[i] < 1000 && tauS[i] > 10 && tauS[i] < 1e6f && tauA[i] > 1 && tauA[i] < 1e4f)) return false;
    return tSiede >= 0 && tSiede < 7200 && eInf > 10 && eInf < 2000 && tauV > 10 && tauV < 1e6f;
  }
};

inline float saettigungHpa(float tC) { return 6.112f * expf(17.62f * tC / (243.12f + tC)); }   // Magnus

struct HeizSim {
  float T = NAN, Ts = 0, e = 0, tVerd = 0, T0 = NAN;
  float gT = 1.0f;   // Tempofaktor Temperatur (aus der Messung gelernt, 1 = Modellparameter); Zeit läuft im Temperaturpfad gT-mal schneller
  bool ok = false;
  void init(float tIst, float hIst) {
    ok = !isnan(tIst);
    T = Ts = T0 = tIst; gT = 1.0f;
    e = isnan(hIst) ? 0.0f : hIst / 100.0f * saettigungHpa(tIst);
    tVerd = 0;
  }
  float rF() const { return e / saettigungHpa(T) * 100.0f; }
  // ofen/verd: Schaltbits (nicht Heizbits). Die LE regelt auf Soll: T wird gedeckelt.
  void step(const HeizModell& m, int art, float dt, float tSoll, bool ofen, bool verd) {
    float Th = ofen ? HeizModell::T_REF + m.D[art] : T;
    float dtT = dt * gT;
    Ts += (Th - Ts) * (1.0f - expf(-dtT / m.tauS[art]));
    T += (Ts - T) * (1.0f - expf(-dtT / m.tauA[art]));
    if (T > tSoll) T = tSoll;
    if (verd) {
      tVerd += dt;
      if (tVerd >= m.tSiede) e += (m.eInf - e) * (1.0f - expf(-dt / m.tauV));
    }
  }
  // Messwerte nachführen (Beobachter): Temperatur und Dampfdruck werden zur Messung gezogen; Dampf in der Messung = Sieden vorbei.
  // frei: dasselbe Modell ohne Nachführung (gT = 1) seit dem Start; aus dem Verhältnis der Anstiege folgt gT (erst ab 6 K Modellanstieg, sonst 1).
  void tempo(const HeizSim& frei, float tMess, float dt) {
    if (isnan(tMess) || isnan(T0) || !(frei.T - T0 >= 6.0f)) return;
    float raw = (tMess - T0) / (frei.T - T0);
    if (raw < 0.25f) raw = 0.25f;
    if (raw > 4.0f) raw = 4.0f;
    gT += (raw - gT) * fminf(1.0f, dt / 60.0f);
  }
  void korrigiere(const HeizModell& m, float tMess, float hMess, float dt) {
    if (isnan(tMess)) return;
    float err = tMess - T;
    Ts += err * fminf(1.0f, dt / 180.0f);
    T += err * fminf(1.0f, dt / 120.0f);
    if (isnan(hMess)) return;
    float em = hMess / 100.0f * saettigungHpa(tMess);
    if (tVerd < m.tSiede && em - e > 4.0f) tVerd = m.tSiede;
    e += (em - e) * fminf(1.0f, dt / 300.0f);
  }
};

// Sekunden bis Temperatur (und bei humid die Feuchte) das Ziel erreichen, Vorwärtssimulation ab dem Zustand s. NAN: nicht erreichbar in 4 h.
inline float heizPrognose(const HeizModell& m, int art, HeizSim s, float tSoll, float hSoll, bool humid, float tol) {
  const float DT = 10.0f, MAX = 4.0f * 3600.0f;
  for (float t = 0; t <= MAX; t += DT) {
    if (s.T >= tSoll - tol && (!humid || s.rF() >= hSoll - tol)) return t;
    s.step(m, art, DT, tSoll, true, humid);
  }
  return NAN;
}

}  // namespace sauna
