# Gehäuse

Das Gehäuse ersetzt das Griffin direkt: Maße für Wandmontage und Kabeldurchführung entsprechen dem Original, der RJ10-Stecker führt wie beim Griffin zur Leistungseinheit.

Zwei gedruckte Teile: **Front** (Display, Platine, Befestigungspfosten) und **Korpus** (Seitenwände, Rückwand mit Schraubenaugen und Kabeldurchführung). Dateien in `hardware/gehaeuse/`: `slicer/*.3mf` (druckfertige PrusaSlicer-Projekte), `step/` (Konstruktionsdaten), `parameter.csv` (alle Maße des Modells). Das Fusion-360-Modell selbst ist nicht Teil des Repos; Änderungen am Gehäuse gehen über die STEP-Dateien oder ein eigenes Modell mit den Maßen aus `parameter.csv`.

![Das zusammengesetzte Gehäuse mit Display](../img/gehaeuse-render.de.png)

_Das zusammengesetzte Gehäuse._

<img src="../img/gehaeuse-front-vorne.png" width="420"> <img src="../img/gehaeuse-front-hinten.png" width="420"> <img src="../img/gehaeuse-korpus-aussen.png" width="420"> <img src="../img/gehaeuse-korpus-innen.png" width="420">

_Front (von vorn und von hinten) und Korpus (von außen und von innen), gerendert aus den 3MF-Dateien._

## Aufbau

- **Material:** PETG. Die Außenwand bleibt etwa auf Raumtemperatur; das Gerät hängt im trockenen Raum außerhalb der Kabine (kein Spritzwasser, keine Dichtung; Tropfkante an der Fuge, Lüftungsschlitze unten).
- **Display:** bündig in der Front mit ca. 2 mm Rahmen ums Glas. Es sitzt auf vier M2,5-Standoffs (8 mm, liegen dem Display bei) an der Platine; die Front-Einheit (Front + Display + Platine) wird komplett abgenommen.
- **Platine:** vier Schrauben **M4 × 6** (bis M4 × 10 möglich, die Löcher sind 10 mm tief) in **M4-Vierkantmuttern** (DIN 562, 7 × 2,2 mm), die in Schlitze der Pfosten geschoben werden. Die Pfosten liegen außerhalb des Displayglases.
- **Halt Front/Korpus:** **acht Magnete** Ø 8 × 3 mm (vier in der Front, vier im Korpus), Taschen 8,2 × 3,2 mm, dahinter je ein Ausstoßloch Ø 2,2 mm zum Herausdrücken. Der Magnetabstand zur WLAN-Antenne des ESP (Sperrzone x 32,5–45,2 mm, y 52,5–84,9 mm auf der Platine) beträgt mehr als 20 mm.
- **Rückwand:** eine Kabeldurchführung (Oval 12 × 14 mm) vor dem Wandloch und zwei Schraubenaugen im Abstand der Wanddübel (20,5 × 67,9 mm, diagonal 71 mm). Befestigt wird mit zwei Holzschrauben 4 mm in den vorhandenen Dübeln, wie beim Griffin.
- **Kabel:** RJ10 steckbar (Stecker 8 × 12 mm mit Clip), das 5-V-Kabel an der Schraubklemme mit ca. 15 cm Reserve einplanen. Bus und 5 V laufen durch das eine Wandloch.
- **Lüftung:** Lüftungsschlitze in der Unterseite (je ca. 7 × 1,6 mm).

Alle Parameter mit Namen (`pcb_*`, `disp_*`, `rj10_*`, `wall_*`, `mag_*`, …) stehen in `hardware/gehaeuse/parameter.csv`.

## ESP32 mit Buchsenleiste statt eingelötet

Der D1 mini32 ist ohne Sockel eingelötet, weil mit Buchsenleiste (ca. 5,5 mm) etwa 2 mm Höhe am unteren Schraubenauge fehlten. Wer eine Buchsenleiste verwenden will, braucht in der Tiefe **mindestens 3 mm mehr** Platz im Bereich des ESP: im Modell den Abstand Platine–Rückwand vergrößern (`wall_z = pcb_t + rj10_h + Luft + wall_back`, die Luft von 1 auf mindestens 4 mm) oder das Schraubenauge (`eye_h`, 3 mm) um 2–3 mm dünner machen, und `u3_h` um die Sockelhöhe erhöhen. Diese Variante wurde nicht gebaut oder getestet.

## Hinweise

- Der Antennenbereich des ESP darf nicht von Metall überdeckt werden; eine Metallfront ginge nur mit Kunststofffenster im Antennenbereich.
- Nach dem Aufbau WLAN-Empfang im Gehäuse und die Wandtemperatur nach einem Saunagang prüfen.
