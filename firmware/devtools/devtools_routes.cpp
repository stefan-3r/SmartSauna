#include "devtools.h"
#if FEATURE_DEVTOOLS
#include <WebServer.h>
#include "console.h"
#include "webui.h"
#include "devtools_cmd.h"

// Nur-Lesen-Zugang: keine Sende-, Konfigurations- oder Neustartbefehle (Allowlist, nicht Blocklist).
static bool cmdAllowedReadOnly(const String& line) {
  int sp = line.indexOf(' ');
  String w = sp < 0 ? line : line.substring(0, sp);
  // "log" fehlt bewusst: log -1 / log 99999 gibt den ganzen Puffer blockierend aus und verdrängt das Log.
  return w == "mark" || w == "note" || w == "status" || w == "help";
}

// Nur-Lesen-Zugang: genau eine kurze Zeile aus druckbarem ASCII (keine Zeilenumbrüche/Steuerzeichen ins Log).
static bool lineSane(const String& s) {
  if (s.length() > 100) return false;
  for (size_t i = 0; i < s.length(); i++) if (s[i] < 0x20 || s[i] > 0x7E) return false;
  return true;
}

// GET /analyse (Analyzer-Seite; "/" ist die Sauna-Seite), GET /log?since=N -> Text, Header X-Next = nächste Sequenznummer. POST /cmd (Body = Befehlszeile).
void devtoolsRegisterRoutes(WebServer& srv, bool (*auth)(), bool (*isAdmin)()) {
  srv.on("/analyse", HTTP_GET, [&srv, auth]() {
    if (!auth()) return;
    srv.send_P(200, "text/html; charset=utf-8", WEBUI_HTML);
  });
  srv.on("/log", HTTP_GET, [&srv, auth]() {
    if (!auth()) return;
    // Zeilenweise senden (chunked): kein großer String auf dem Heap, der Webserver kopiert nichts mehr am Stück (Heap ist knapp)
    uint32_t from = 0, next = Con.range((uint32_t)srv.arg("since").toInt(), 6000, from);
    char nx[12]; snprintf(nx, sizeof nx, "%lu", (unsigned long)next);
    srv.sendHeader("X-Next", nx);
    srv.setContentLength(CONTENT_LENGTH_UNKNOWN);
    srv.send(200, "text/plain; charset=utf-8", "");
    char ln[330];
    for (uint32_t s = from; s < next; s++) if (Con.line(s, ln, sizeof ln)) srv.sendContent(ln);
    srv.sendContent("");   // Ende der chunked-Antwort
  });
  srv.on("/cmd", HTTP_POST, [&srv, auth, isAdmin]() {
    if (!auth()) return;
    String line = srv.arg("plain");
    line.trim();
    if (line.length() > 400) { srv.send(413, "text/plain", "too large\n"); return; }
    if (!isAdmin()) {
      if (!lineSane(line)) { Con.printf("# Nur-Lesen: Zeile abgelehnt (Zeichen/Laenge)\n"); srv.send(400, "text/plain", "bad request\n"); return; }
      String seg[8];
      int n = devtoolsSplitCmds(line, seg, 8);
      for (int i = 0; i < n; i++)   // jeder Einzelbefehl muss erlaubt sein (sonst ließe sich ein verbotener Befehl hinter einem erlaubten verstecken)
        if (!cmdAllowedReadOnly(seg[i])) { Con.printf("# Nur-Lesen: Befehl abgelehnt\n"); srv.send(403, "text/plain", "forbidden\n"); return; }
    }
    if (line.length()) devtoolsHandleCmd(line);
    srv.send(200, "text/plain", "ok\n");
  });
}
#endif
