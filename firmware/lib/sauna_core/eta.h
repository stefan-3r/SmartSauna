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
// Verdampfer (Schaltbit an): bis zum Sieden (tSiede) wirkt nur der Anteil ofenVorSieden von D, die relative Feuchte bleibt gleich (Messung).
//   Danach heizt der Dampf die Kabine zusätzlich (qDampf) und der absolute Dampfdruck e (hPa) steigt mit der Verdampferleistung rDampf.
//   Bereit ist Feucht, wenn e den Wert erreicht hat, den die Soll-Feuchte bei der real erreichten Temperatur verlangt:
//   hSoll * Sättigungsdruck(tSoll + tUeber) (Magnus); die LE heizt etwas über das Soll (gemessen 57-58 °C bei Soll 55).
//   Den Siedebeginn erkennt der Beobachter am Anstieg der relativen Feuchte; danach gibt es keine Siedezeit mehr. Davor zählt die bisherige
//   Laufzeit des Verdampfers, und solange nichts zu sehen ist, fehlen noch mindestens SIEDE_REST Sekunden.
// Ofen: Fit an einen Heißlauf (18 -> 90 °C, bereit nach 57 min, RMSE 0,8 K). Verdampfer: Fit an einen Feuchtlauf
// (18 °C / 35 % -> 55 °C / 75 %, bereit nach 34 min, RMSE 0,4 K und 3 hPa) mit unveränderten Ofenwerten.
struct HeizModell {
  float D = 102.0f;                         // Gleichgewichtsabstand über T_REF in K
  float tauS = 2780.0f;                     // Zeitkonstante Steine in s
  float tauA = 288.0f;                      // Verzögerung Luft/Fühler in s
  float ofenVorSieden = 0.60f;              // Anteil von D, solange der Verdampfer noch nicht siedet
  float qDampf = 0.008f;                    // K/s Dampfwärme nach dem Sieden
  float tSiede = 950.0f;                    // s von Verdampfer ein bis zum Dampf
  float rDampf = 0.107f;                    // hPa/s Anstieg des Dampfdrucks nach dem Sieden
  float tUeber = 2.0f;                      // K, um die die LE bei Feucht über das Soll heizt
  static constexpr float T_REF = 20.0f;
  bool valid() const {
    return D > 20 && D < 1000 && tauS > 10 && tauS < 1e6f && tauA > 1 && tauA < 1e4f && ofenVorSieden > 0 && ofenVorSieden <= 1.5f &&
           qDampf >= 0 && qDampf < 0.1f && tSiede >= 0 && tSiede < 7200 && rDampf > 0.001f && rDampf < 10;
  }
};

inline float saettigungHpa(float tC) { return 6.112f * expf(17.62f * tC / (243.12f + tC)); }   // Magnus

struct HeizSim {
  float T = NAN, Ts = 0, e = 0, tVerd = 0, T0 = NAN;   // tVerd: Siedefortschritt in s
  float tLauf = 0, rfMin = 100.0f;   // Laufzeit des Verdampfers, kleinste gemessene rF seit seinem Start
  bool siedet = false;               // in der Messung gesehen (oder bei Übernahme angenommen)
  static constexpr float SIEDE_REST = 60.0f, SIEDE_SPRUNG = 8.0f;   // s; %-Punkte über rfMin
  float gT = 1.0f;   // Tempofaktor Temperatur (aus der Messung gelernt, 1 = Modellparameter); Zeit läuft im Temperaturpfad gT-mal schneller
  bool ok = false;
  void init(float tIst, float hIst) {
    ok = !isnan(tIst);
    T = Ts = T0 = tIst; gT = 1.0f;
    e = isnan(hIst) ? 0.0f : hIst / 100.0f * saettigungHpa(tIst);
    tVerd = tLauf = 0; rfMin = 100.0f; siedet = false;
  }
  float rF() const { return e / saettigungHpa(T) * 100.0f; }
  // ofen/verd: Schaltbits (nicht Heizbits). Die LE regelt auf Soll: T wird gedeckelt.
  void step(const HeizModell& m, float dt, float tSoll, bool ofen, bool verd) {
    if (verd) { tVerd += dt; tLauf += dt; }
    const bool dampf = verd && (siedet || tVerd >= m.tSiede);
    float Th = ofen ? HeizModell::T_REF + m.D * (verd && !dampf ? m.ofenVorSieden : 1.0f) : T;
    float dtT = dt * gT;
    const float satAlt = saettigungHpa(T);
    Ts += (Th - Ts) * (1.0f - expf(-dtT / m.tauS));
    T += (Ts - T) * (1.0f - expf(-dtT / m.tauA));
    if (dampf) T += m.qDampf * dtT;
    if (T > tSoll) T = tSoll;
    if (dampf) e = fminf(e + m.rDampf * dt, saettigungHpa(T + m.tUeber));
    else if (verd) e *= fmaxf(1.0f, saettigungHpa(T) / satAlt);   // nur beim Aufheizen; Deckeln auf Soll nimmt keinen Dampf weg
  }
  // Messwerte nachführen (Beobachter): Temperatur und Dampfdruck werden zur Messung gezogen; Feuchtesprung in der Messung = es siedet.
  // Ohne Sprung nach 1,5 * tSiede Laufzeit (z. B. Kabine schon feucht) wird Sieden angenommen.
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
    if (tLauf > 0 && !siedet) {
      rfMin = fminf(rfMin, hMess);
      if (hMess - rfMin >= SIEDE_SPRUNG || tLauf >= 1.5f * m.tSiede) { siedet = true; tVerd = fmaxf(tVerd, m.tSiede); }
      else tVerd = fminf(tVerd, fmaxf(0.0f, m.tSiede - SIEDE_REST));
    }
    e += (em - e) * fminf(1.0f, dt / 60.0f);
  }
};

// Sekunden bis Temperatur (und bei humid die Feuchte) das Ziel erreichen, Vorwärtssimulation ab dem Zustand s. NAN: nicht erreichbar in 4 h.
inline float heizPrognose(const HeizModell& m, HeizSim s, float tSoll, float hSoll, bool humid, float tol) {
  const float DT = 10.0f, MAX = 4.0f * 3600.0f;
  for (float t = 0; t <= MAX; t += DT) {
    if (s.T >= tSoll - tol && (!humid || s.e >= (hSoll - tol) / 100.0f * saettigungHpa(tSoll + m.tUeber))) return t;
    s.step(m, DT, tSoll, true, humid);
  }
  return NAN;
}

}  // namespace sauna
