/*
 * IL CHIP CHE IMPARA — Modulo 8, approfondimento di E8.4
 * "Il server delle schede"
 *
 * Gira su una SECONDA scheda ESP32-S3, non sulla XIAO della ventola.
 * Fa una cosa sola: e' un piccolo web server di casa. Tiene in memoria le
 * pagine dei tuoi dispositivi e le consegna a chi le chiede dal browser
 * (computer, telefono, tablet) collegato allo stesso Wi-Fi.
 *
 *   http://pannello.local/          l'elenco dei dispositivi
 *   http://pannello.local/ventola   il pannello di E8.4
 *
 * Se il nome pannello.local non funziona (succede su alcuni telefoni),
 * usa l'indirizzo IP che il monitor seriale stampa all'avvio.
 *
 * La pagina arriva al browser, e da li' si collega da sola alla bacheca
 * MQTT, come quando apri pannello.html con un doppio clic: questa scheda
 * non legge i fogli della ventola, consegna solo la pagina.
 *
 * Per aggiungere un dispositivo: scrivi la sua pagina in una costante
 * come PAGINA_VENTOLA, aggiungi una riga in setup() con server.on(...)
 * e un collegamento nell'elenco di PAGINA_ELENCO.
 *
 * Librerie: WebServer, ESPmDNS e WiFi sono gia' nel pacchetto esp32.
 * segreti.h: lo stesso di E8.2 (nome e password della rete).
 *
 * STATO: DA PROVARE. Scritto il 29/11/2026, non compilato.
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include "segreti.h"

const char *NOME_SERVER = "pannello";   // diventa http://pannello.local/

WebServer server(80);                  // 80: la porta delle pagine web

// ---- Le pagine -------------------------------------------------------------
// R"PAGINA( ... )PAGINA" e' una stringa "grezza": dentro puoi incollare la
// pagina cosi' com'e', virgolette comprese, senza toccare niente.

const char PAGINA_ELENCO[] PROGMEM = R"PAGINA(<!DOCTYPE html>
<html lang="it">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Il chip che impara — i miei dispositivi</title>
<style>
  body { font-family: Arial, sans-serif; margin: 0; background: #F4F7F5; color: #1F2D27; }
  header { background: #145A45; color: #fff; padding: 12px 20px; font-size: 22px; }
  main { max-width: 720px; margin: 0 auto; padding: 16px; }
  a.scheda { display: block; background: #fff; border-radius: 10px; padding: 16px;
             margin: 12px 0; font-size: 22px; color: #145A45; text-decoration: none;
             box-shadow: 0 1px 4px rgba(0,0,0,0.1); }
  small { color: #5A6B62; display: block; font-size: 15px; margin-top: 4px; }
</style>
</head>
<body>
<header>Il chip che impara — i miei dispositivi</header>
<main>
  <a class="scheda" href="/ventola">La ventola<small>Il pannello di E8.4: stato, punteggio, grafico</small></a>
  <!-- Un dispositivo nuovo? Aggiungi qui il suo collegamento. -->
</main>
</body>
</html>
)PAGINA";

const char PAGINA_VENTOLA[] PROGMEM = R"PAGINA(<!DOCTYPE html>
<!--
  IL CHIP CHE IMPARA — Modulo 8, esercizi E8.4 ed E8.5
  "Il pannello"

  Una pagina sola, senza installare niente. Si iscrive alla bacheca MQTT e
  mostra quello che la ventola di E8.3 appende: lo stato, il punteggio di
  anomalia e il suo andamento nell'ultimo minuto.

  Si apre in due modi:
    - dal sito del libro, con la tua identita' in fondo all'indirizzo:
      pannello.html?id=a1b2c3
    - facendo doppio clic su questo file, e scrivendo l'identita' nella casella.

  La pagina ricorda l'identita' scritta. Il pulsante "Cambia scheda", in
  fondo, la dimentica: chiude il collegamento, svuota il pannello e
  ripresenta la casella.

  La differenza con il template della bozza da cui il libro e' partito sta
  tutta nella riga <script src=...mqtt...>: senza una libreria MQTT, una
  pagina web non puo' parlare con una bacheca, per quanto sembri viva.

  Scritto per i browser dei tablet vecchi: niente sintassi moderna, e la
  libreria MQTT alla versione 4, che li sopporta meglio della 5.

  29/11/2026: aggiunto il pulsante "Cambia scheda".

  STATO: DA PROVARE. Scritto il 18/09/2026. Da verificare: l'indirizzo
  wss della bacheca pubblica e il funzionamento su un tablet vecchio vero.
-->
<html lang="it">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Pannello della ventola</title>
<script src="https://cdn.jsdelivr.net/npm/mqtt@4.3.7/dist/mqtt.min.js"></script>
<style>
  * { box-sizing: border-box; }
  body { margin: 0; font-family: Calibri, "Segoe UI", Arial, sans-serif;
         background: #F2F5F3; color: #1B2420; }
  header { background: #145A45; color: #fff; padding: 14px 20px; }
  header h1 { margin: 0; font-size: 22px; font-weight: 600; }
  main { max-width: 760px; margin: 0 auto; padding: 16px; }
  .riquadro { background: #fff; border: 1px solid #D6DCD8; border-radius: 10px;
              padding: 18px; margin-bottom: 14px; }
  #stato { font-size: 44px; font-weight: 700; text-align: center; padding: 26px 10px;
           border-radius: 10px; color: #fff; background: #5A6B62; }
  .normale  { background: #3D9A4B !important; }
  .sospetto { background: #C0501E !important; }
  .fermata  { background: #D8352A !important; }
  .vecchio  { opacity: 0.35; }
  .numeri { display: table; width: 100%; }
  .numeri div { display: table-cell; text-align: center; }
  .numeri b { display: block; font-size: 32px; }
  .numeri span { color: #5A6B62; font-size: 15px; }
  canvas { width: 100%; height: 160px; display: block; }
  #riga { color: #5A6B62; font-size: 15px; text-align: center; }
  input { font-size: 18px; padding: 6px 8px; width: 120px; }
  button { font-size: 18px; padding: 6px 14px; background: #145A45; color: #fff;
           border: 0; border-radius: 6px; }
  #reimposta { background: #5A6B62; font-size: 15px; }
  #piede { text-align: center; }
</style>
</head>
<body>
<header><h1>Il chip che impara — la ventola</h1></header>
<main>
  <div class="riquadro" id="chiedi">
    Identità della scheda (la stampa E8.3 all'avvio):
    <input id="campo" maxlength="6" placeholder="a1b2c3">
    <button onclick="usaCampo()">Collega</button>
  </div>

  <div id="stato">in attesa</div>

  <div class="riquadro numeri">
    <div><b id="punteggio">—</b><span>punteggio di anomalia</span></div>
    <div><b id="soglia">—</b><span>soglia</span></div>
  </div>

  <div class="riquadro">
    <canvas id="grafico" width="700" height="160"></canvas>
  </div>

  <p id="riga">Non ancora collegato alla bacheca.</p>
  <p id="piede"><button id="reimposta" onclick="reimposta()" style="display:none">Cambia scheda</button></p>
</main>

<script>
// La bacheca pubblica, lo stesso broker di E8.2. Una pagina web non puo'
// usare la porta 1883 della scheda: parla con la bacheca attraverso un
// WebSocket cifrato (wss), che il broker offre su un'altra porta.
var INDIRIZZO = "wss://broker.hivemq.com:8884/mqtt";

var storia = [];          // gli ultimi sessanta punteggi, uno al secondo
var soglia = null;
var ultimoArrivo = 0;
var presente = "?";
var cliente = null;

function leggiIdentita() {
  var m = /[?&]id=([0-9a-fA-F]{6})/.exec(location.search);
  if (m) return m[1].toLowerCase();
  try { return localStorage.getItem("identita"); } catch (e) { return null; }
}

function usaCampo() {
  var v = document.getElementById("campo").value.trim().toLowerCase();
  if (!/^[0-9a-f]{6}$/.test(v)) { alert("Sei caratteri, cifre e lettere da a a f."); return; }
  try { localStorage.setItem("identita", v); } catch (e) {}
  collega(v);
}

function collega(id) {
  document.getElementById("chiedi").style.display = "none";
  document.getElementById("reimposta").style.display = "";
  var radice = "chipcheimpara/" + id + "/";
  var questo = mqtt.connect(INDIRIZZO, {
    clientId: "pannello-" + id + "-" + Math.floor(Math.random() * 100000),
    reconnectPeriod: 3000
  });
  cliente = questo;
  questo.on("connect", function () {
    if (questo !== cliente) return;   // un collegamento vecchio, chiuso da "Cambia scheda"
    // La pagina si iscrive: e' lei che ascolta, la scheda parla soltanto.
    questo.subscribe(radice + "ventola");
    questo.subscribe(radice + "presenza");
    scriviRiga();
  });
  questo.on("close", scriviRiga);
  questo.on("message", function (topic, dati, pacchetto) {
    if (questo !== cliente) return;
    var testo = dati.toString();
    if (topic === radice + "presenza") { presente = testo; aggiorna(null, false); return; }
    // "retain": e' il messaggio conservato dalla bacheca, scritto chissa' quando.
    // Si mostra, ma non si spaccia per una notizia di adesso.
    try { aggiorna(JSON.parse(testo), pacchetto.retain); } catch (e) { /* non valido: si ignora */ }
  });
}

// "Cambia scheda": dimentica l'identita', chiude il collegamento e riporta
// la pagina come appena aperta, con la casella da riempire.
function reimposta() {
  try { localStorage.removeItem("identita"); } catch (e) {}
  if (cliente) { var vecchio = cliente; cliente = null; vecchio.end(true); }
  storia = []; soglia = null; ultimoArrivo = 0; presente = "?";
  document.getElementById("punteggio").innerHTML = "&mdash;";
  document.getElementById("soglia").innerHTML = "&mdash;";
  var riquadro = document.getElementById("stato");
  riquadro.innerHTML = "in attesa";
  riquadro.className = "";
  document.getElementById("campo").value = "";
  document.getElementById("chiedi").style.display = "";
  document.getElementById("reimposta").style.display = "none";
  // Se l'identita' era nell'indirizzo (?id=...), la tolgo anche da li'.
  if (location.search && window.history && history.replaceState) {
    try { history.replaceState(null, "", location.pathname); } catch (e) {}
  }
  disegna();
  scriviRiga();
}

function virgola(x) { return x.toFixed(3).replace(".", ","); }

function aggiorna(d, conservato) {
  var riquadro = document.getElementById("stato");
  if (d) {
    if (!conservato) ultimoArrivo = Date.now();
    soglia = d.soglia;
    if (!conservato) {
      storia.push(d.punteggio);
      if (storia.length > 60) storia.shift();
    }
    document.getElementById("punteggio").innerHTML = virgola(d.punteggio);
    document.getElementById("soglia").innerHTML = virgola(d.soglia);
    riquadro.innerHTML = d.stato.toUpperCase();
    riquadro.className = d.stato;
  }
  if (presente === "offline") {
    riquadro.innerHTML = "SCHEDA SPENTA";
    riquadro.className = "";
  }
  disegna();
  scriviRiga();
}

// Il silenzio e' un'informazione: se la scheda non scrive da piu' di cinque
// secondi, il pannello lo dice invece di mostrare l'ultimo stato come se
// fosse di adesso.
function scriviRiga() {
  var r = document.getElementById("riga");
  var riquadro = document.getElementById("stato");
  var s = ultimoArrivo ? Math.round((Date.now() - ultimoArrivo) / 1000) : -1;
  // Uno stato vecchio si sbiadisce: non deve sembrare di adesso.
  if (s < 0 || s > 5) { if (riquadro.className.indexOf("vecchio") < 0) riquadro.className += " vecchio"; }
  else riquadro.className = riquadro.className.replace(" vecchio", "");
  if (!cliente) { r.innerHTML = "Non ancora collegato alla bacheca."; return; }
  if (!cliente.connected) { r.innerHTML = "Non collegato alla bacheca: riprovo..."; return; }
  if (s < 0) { r.innerHTML = "Collegato alla bacheca. La scheda non ha ancora parlato."; return; }
  r.innerHTML = s <= 5 ? "Ultimo messaggio: adesso." :
    "Ultimo messaggio " + s + " secondi fa. La scheda tace.";
}

function disegna() {
  var c = document.getElementById("grafico"), g = c.getContext("2d");
  var W = c.width, H = c.height;
  g.clearRect(0, 0, W, H);
  var max = soglia ? soglia * 2 : 1;
  for (var i = 0; i < storia.length; i++) if (storia[i] > max) max = storia[i];
  var passo = W / 60;
  for (i = 0; i < storia.length; i++) {
    var h = storia[i] / max * (H - 10);
    g.fillStyle = soglia !== null && storia[i] > soglia ? "#C0501E" : "#3D9A4B";
    g.fillRect(i * passo + 1, H - h, passo - 2, h);
  }
  if (soglia !== null) {
    var y = H - soglia / max * (H - 10);
    g.strokeStyle = "#1B2420"; g.setLineDash([8, 6]); g.lineWidth = 2;
    g.beginPath(); g.moveTo(0, y); g.lineTo(W, y); g.stroke(); g.setLineDash([]);
    g.fillStyle = "#1B2420"; g.font = "15px Calibri, Arial"; g.fillText("soglia", 6, y - 6);
  }
}

setInterval(scriviRiga, 1000);
var id = leggiIdentita();
if (id) collega(id);
</script>
</body>
</html>
)PAGINA";

// ---- Le risposte ------------------------------------------------------------
void mandaElenco()  { server.send_P(200, "text/html; charset=utf-8", PAGINA_ELENCO); }
void mandaVentola() { server.send_P(200, "text/html; charset=utf-8", PAGINA_VENTOLA); }
void nonTrovata()   { server.send(404, "text/plain; charset=utf-8", "Pagina non trovata. Prova con / oppure /ventola"); }

void setup() {
  Serial.begin(115200);
  delay(1000);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_NOME, WIFI_PASSWORD);
  Serial.print("Mi collego al Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Collegato. Indirizzo IP: ");
  Serial.println(WiFi.localIP());

  if (MDNS.begin(NOME_SERVER)) {
    Serial.print("Nome nella rete di casa: http://");
    Serial.print(NOME_SERVER);
    Serial.println(".local/");
  } else {
    Serial.println("Nome .local non disponibile: usa l'indirizzo IP.");
  }

  server.on("/", mandaElenco);
  server.on("/ventola", mandaVentola);
  // server.on("/serra", mandaSerra);      // un dispositivo futuro
  server.onNotFound(nonTrovata);
  server.begin();
  MDNS.addService("http", "tcp", 80);
  Serial.println("Server delle schede pronto.");
}

void loop() {
  server.handleClient();     // risponde ai browser che chiedono una pagina
  delay(2);
}
