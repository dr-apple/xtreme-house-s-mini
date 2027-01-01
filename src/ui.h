// Weboberfläche des xtreme house S-Mini: nur der gerätespezifische Teil. Design, Kopfzeile, Reiter, Sprache, Sicherung, Firmware und Neustart kommen aus xtreme-house-core (web_ui.h).
#pragma once
#include <Arduino.h>


static const char XH_P_TITLE[] PROGMEM = "xtreme house S-Mini";
static const char XH_P_HEADEXTRA[] PROGMEM = R"HTML()HTML";
static const char XH_P_LOGO[] PROGMEM = R"HTML(<img class="logo" alt="" src="data:image/png;base64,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">)HTML";
static const char XH_P_DEVJS[] PROGMEM = R"HTML(
// Das Logo dient auch als Symbol im Browser-Tab
(function(){var l=document.createElement("link");l.rel="icon";l.href=document.querySelector("img.logo").src;document.head.appendChild(l);})();
var GW=[["Licht","Light"],["Heizlüfter","Fan heater"],["Elektrische Heizung","Electric heater"],["Ventilator","Fan"],["Steckdose","Socket"],["Pumpe","Pump"],["Rollladen","Blind"],["Frei","Free"],["Garagentor","Garage door"],["Ventil","Valve"],["Sirene","Siren"],["Lautsprecher","Speaker"],["Subwoofer","Subwoofer"],["Summer","Buzzer"],["Türöffner","Door opener"],["Leinwand","Projection screen"],["Zeitschalter","Timer"]];
var GWI=GW.slice(0,16).concat([["Licht dimmen","Dimmable light"]]);
var GWX=[6,8,15];  // brauchen zwei Relais, gibt es hier nicht
function DEV_NAME(c){return c.ch&&c.ch[0]&&c.ch[0].n;}  // Name ohne eigenen Eintrag
var DEV_VIEWS=["relais","plan","status","einst"];
var TXD={
de:{relais:"Steuerung",eing:"Eingänge",konfig:"Konfiguration",netz:"Netzwerk",aus:"Aus",an:"An",schalter:"Schalter",
 kanal:"Kanal",name:"Name",gewerk:"Gewerk",raum:"Raum",impuls:"Impuls (ms)",zeitAb:"Abschaltung nach (ms)",ventMax:"Schließt spätestens nach (min)",ventHint:"Das Gerät schließt das Ventil von selbst, auch ohne WLAN und Home Assistant.",schliesst:"schließt in",
 ort:"Gerätename",ortPh:"z. B. Küche (leer = Name des Relais)",mroom:"Raum",ortHint:"Name und Raum erscheinen in Home Assistant. Ein eigener Name und Raum des Relais haben Vorrang.",
 raumKeiner:"– kein Raum –",raumEigen:"Eigener Raum…",raumEigenPh:"Raumname eingeben",
 keineKanaele:"Das Relais ist ausgeschaltet. Unter Einstellungen einrichten.",keineEing:"Keine Eingänge aktiv. Unter Einstellungen einrichten.",
 wlan1:"WLAN 1",wlan2:"WLAN 2",ssid:"Netzwerk (SSID)",passwort:"Passwort",gespeichertPw:"gespeichert, leer lassen zum Behalten",leerPw:"Passwort",mqtt:"MQTT-Server",host:"Adresse",port:"Port",benutzer:"Benutzer",mqttPass:"Passwort",
 setupHinweis:"Kein WLAN verbunden. Das Gerät ist im offenen Setup-Netz „XHSM-Setup“ erreichbar (ohne Passwort).",
 version:"Version",ip:"IP-Adresse",wlanStatus:"WLAN",mqttStatus:"MQTT",verbunden:"Verbunden",getrennt:"Getrennt",betrieb:"Betriebszeit",speicher:"Freier Speicher",neustartGrund:"Letzter Neustart",signal:"Signal",setupNetz:"Setup-Netz",ja:"Ja",nein:"Nein",
 
 ausgaenge:"Relais",haltezeit:"Haltezeit (ms)",langdruck:"Langdruck auslösen",langNachZeit:"nach Haltezeit",langLoslassen:"beim Loslassen",taster:"Taster",einzel:"Einzel",mehrfach:"Mehrfach",
 geraetename:"Gerätename",gestenFest:"Licht dimmen: Einzel, Doppel und Lang sind immer aktiv.",
 kopplung:"Schaltet",kGeraet:"im Gerät",kHa:"nur Home Assistant",kHintAn:"Der Eingang schaltet das Relais direkt im Gerät, auch ohne WLAN.",kHintMehr:"Einzel schaltet im Gerät. Doppel, dreifach und lang gehen an Home Assistant.",kHintAus:"Der Eingang meldet sich nur bei Home Assistant.",
 aktiv:"Aktiv",inaktiv:"Inaktiv",gekoppelt:"schaltet im Gerät",nurHa:"Home Assistant",eingang:"Eingang",
 eingTestTitel:"Eingänge testen",eingTestHinweis:"Knopf gedrückt halten simuliert einen Tastendruck, loslassen beendet ihn.",eingTestAlleLos:"Alle loslassen",
 geraet:"Verhalten",pon:"Einschaltverhalten",letzter:"Letzter Zustand",ponHint:"Gilt nach einem Stromausfall. Ventile, Summer, Zeitschalter und Türöffner laufen nie von selbst los.",
 sicherheit:"Sicherheit",newpass:"Neues Passwort",pwHint:"Mindestens 8 Zeichen. Zum Entfernen den Knopf darunter nutzen.",setpw:"Passwort setzen",clearpw:"Passwort entfernen",pwset:"Passwort gespeichert",pwclr:"Passwort entfernt",pwKurz:"Mindestens 8 Zeichen",
 werk:"Werkseinstellungen",werkHint:"Löscht alle Einstellungen, auch WLAN und MQTT.",werkWarn:"Wirklich alle Einstellungen löschen? Das Gerät ist danach nur noch über sein Setup-Netz erreichbar.",
 offline:"Gerät nicht erreichbar"},
en:{relais:"Control",eing:"Inputs",konfig:"Configuration",netz:"Network",aus:"Off",an:"On",schalter:"Switch",
 kanal:"Channel",name:"Name",gewerk:"Type",raum:"Room",impuls:"Pulse (ms)",zeitAb:"Switch off after (ms)",ventMax:"Closes after at most (min)",ventHint:"The device closes the valve by itself, even without Wi-Fi and Home Assistant.",schliesst:"closes in",
 ort:"Device name",ortPh:"e.g. kitchen (empty = name of the relay)",mroom:"Room",ortHint:"Name and room are shown in Home Assistant. A name and room set for the relay take precedence.",
 raumKeiner:"– no room –",raumEigen:"Custom room…",raumEigenPh:"Enter room name",
 keineKanaele:"The relay is disabled. Go to Settings.",keineEing:"No inputs active. Go to Settings.",
 wlan1:"Wi-Fi 1",wlan2:"Wi-Fi 2",ssid:"Network (SSID)",passwort:"Password",gespeichertPw:"saved, leave empty to keep",leerPw:"Password",mqtt:"MQTT server",host:"Address",port:"Port",benutzer:"User",mqttPass:"Password",
 setupHinweis:"No Wi-Fi connected. The device is reachable in the open setup network “XHSM-Setup” (no password).",
 version:"Version",ip:"IP address",wlanStatus:"Wi-Fi",mqttStatus:"MQTT",verbunden:"Connected",getrennt:"Disconnected",betrieb:"Uptime",speicher:"Free memory",neustartGrund:"Last restart",signal:"Signal",setupNetz:"Setup network",ja:"Yes",nein:"No",
 
 ausgaenge:"Relay",haltezeit:"Hold time (ms)",langdruck:"Long press triggers",langNachZeit:"after hold time",langLoslassen:"on release",taster:"Button",einzel:"Single",mehrfach:"Multi",
 geraetename:"Device name",gestenFest:"Dimmable light: single, double and long are always active.",
 kopplung:"Controls",kGeraet:"the device",kHa:"Home Assistant only",kHintAn:"The input switches the relay directly in the device, even without Wi-Fi.",kHintMehr:"Single switches in the device. Double, triple and long go to Home Assistant.",kHintAus:"The input only reports to Home Assistant.",
 aktiv:"Active",inaktiv:"Inactive",gekoppelt:"switches in the device",nurHa:"Home Assistant",eingang:"Input",
 eingTestTitel:"Test inputs",eingTestHinweis:"Hold a button to simulate a press, release ends it.",eingTestAlleLos:"Release all",
 geraet:"Behaviour",pon:"Power-on behaviour",letzter:"Last state",ponHint:"Applies after a power failure. Valves, buzzers, timers and door openers never start on their own.",
 sicherheit:"Security",newpass:"New password",pwHint:"At least 8 characters. Use the button below to remove it.",setpw:"Set password",clearpw:"Remove password",pwset:"Password saved",pwclr:"Password removed",pwKurz:"At least 8 characters",
 werk:"Factory reset",werkHint:"Deletes all settings, including Wi-Fi and MQTT.",werkWarn:"Really delete all settings? Afterwards the device is only reachable through its setup network.",
 offline:"Device not reachable"}
};

// Zwei Karten nebeneinander über die ganze Breite, eine allein füllt sie, schmal untereinander
var GRID='<div class="grid" style="grid-template-columns:repeat(auto-fit,minmax(250px,1fr))">';
var D=null, cfgMOwn=false, tstHeld=0;
function gn(list,g){var e=list[g];return e?(LANG==="en"?e[1]:e[0]):"?";}
function num(v,n){return Number(v||0).toFixed(n).replace(".",LANG==="en"?".":",");}
function kv(k,v){return '<div class="k">'+esc(t(k))+'</div><div class="v">'+v+'</div>';}
function devRender(v){
  if(v==="relais")renderRelais();
  else renderStatus();
}
function poll(id,url,ms,draw){
  var load=function(){
    api("GET",url).then(function(s){if($(id))draw(s);}).catch(function(e){
      if(e&&e.message==="HTTP 503")return;  // Update-Prüfung läuft, gleich erneut
      var b=$(id);if(b)b.innerHTML='<div class="banner">'+esc(t("offline"))+'</div>';
    });
  };
  load();setTimer(load,ms);
}

// ---------- Steuerung
function renderRelais(){
  // Die Testknöpfe stehen außerhalb der Teile, die laufend neu gezeichnet werden
  $("view").innerHTML='<h1>'+t("relais")+'</h1><div id="rbody"></div>'+
    '<div class="section"><h2>'+t("eing")+'</h2><div id="ebody"></div><div class="card" style="margin-top:12px"><h3>'+esc(t("eingTestTitel"))+'</h3><p class="hint">'+esc(t("eingTestHinweis"))+'</p>'+
    '<div class="grid" style="grid-template-columns:repeat(2,1fr);margin-top:10px"><button class="btn sec tst" data-in="1" type="button">1</button><button class="btn sec tst" data-in="2" type="button">2</button></div>'+
    '<div class="btns" style="margin-top:12px;grid-template-columns:1fr"><button class="btn bad" id="tstAll" type="button">'+esc(t("eingTestAlleLos"))+'</button></div></div></div>'+
    '<div class="hint" id="mbody" style="margin-top:16px;text-align:center"></div>';
  poll("rbody","/api/state",1000,function(s){
    drawEing(s);
    var sys=s.sys,html=(sys.ap?'<div class="banner">'+esc(t("setupHinweis"))+'</div>':"");
    var cards="";
    s.ch.forEach(function(c,i){
      var n=i+1,head='<div style="flex:1;min-width:0"><h3>'+esc(c.n)+'</h3><div class="kind">'+esc(gn(GW,c.g))+'</div></div>';
      if(c.sw){
        cards+='<div class="card"><div class="row">'+head+
          '<button class="switch" role="switch" aria-checked="'+(c.on?"true":"false")+'" data-act="relay" data-ch="'+n+'" data-v="'+(c.on?0:1)+'" aria-label="'+esc(c.n)+'"></button></div>'+
          '<div class="state" style="margin-top:10px">'+(c.on?t("an"):t("aus"))+(c.left!==undefined?" · "+t("schliesst")+" "+(c.left>90?Math.ceil(c.left/60)+" min":c.left+" s"):"")+'</div></div>';
      }
    });
    html+=cards?GRID+cards+'</div>':'<div class="empty">'+esc(t("keineKanaele"))+'</div>';
    $("rbody").innerHTML=html;
    $("mbody").textContent=sys.ip+" · v"+sys.v;
  });
}
function drawEing(s){
  var h="";
  s.in.forEach(function(c,i){
    if(!c.en)return;
    var kind=t(c.t===1?"schalter":"taster");
    h+='<div class="card"><div class="row"><div style="flex:1;min-width:0"><h3>'+esc(c.n)+'</h3><div class="kind">'+esc(gn(GWI,c.g))+' · '+t("kanal")+' '+(i+1)+' · '+esc(kind)+' · '+esc(t(c.l?"gekoppelt":"nurHa"))+'</div></div>'+
      '<div class="state'+(c.on?' on':'')+'">'+esc(t(c.on?"aktiv":"inaktiv"))+'</div></div></div>';
  });
  $("ebody").innerHTML=h?GRID+h+'</div>':'<div class="empty">'+esc(t("keineEing"))+'</div>';
}
function bad(){toast(t("fehler"));}
document.addEventListener("click",function(e){
  var el=e.target.closest("[data-act]");
  if(!el)return;
  var a=el.dataset.act;
  if(a==="relay"){el.disabled=true;api("POST","/api/relay?ch="+el.dataset.ch+"&v="+el.dataset.v).catch(bad);}
});
// ---------- Testknöpfe der Eingänge
function tstSend(n,v){return api("POST","/api/input?ch="+n+"&v="+v).catch(function(){});}
document.addEventListener("pointerdown",function(e){
  var b=e.target.closest&&e.target.closest(".tst");
  if(b){tstHeld=+b.dataset.in;tstSend(tstHeld,1);}
});
function tstRelease(){if(tstHeld){var n=tstHeld;tstHeld=0;tstSend(n,0).then(function(){return tstSend(n,"x");});}}
document.addEventListener("pointerup",tstRelease);
document.addEventListener("pointercancel",tstRelease);

// ---------- Status
function renderStatus(){
  $("view").innerHTML='<h1>'+t("status")+'</h1><div id="sbody"><div class="empty">…</div></div>';
  poll("sbody","/api/state",3000,function(s){
    var y=s.sys,up=y.up,h=Math.floor(up/3600),mi=Math.floor((up%3600)/60);
    $("sbody").innerHTML='<div class="card kv">'+
      kv("version",esc(y.v))+
      kv("wlanStatus",'<span class="dot'+(y.sta?' ok':'')+'"></span>'+esc(y.sta?y.ssid:t("getrennt")))+
      kv("ip",esc(y.ip))+kv("signal",y.sta?esc(y.rssi+" dBm"):"–")+
      kv("mqttStatus",'<span class="dot'+(y.mqtt?' ok':'')+'"></span>'+esc(t(y.mqtt?"verbunden":"getrennt")))+
      kv("setupNetz",t(y.ap?"ja":"nein"))+
      kv("betrieb",esc((h?h+"h ":"")+(mi?mi+"min ":"")+up%60+"s"))+
      kv("speicher",Math.round(y.heap/1024)+" KB")+kv("neustartGrund",esc(y.reset))+'</div>';
  });
}

// ---------- Einstellungen: alles auf einer Seite, als Karten
function saveBtn(id){return '<div class="btns" style="margin-top:12px"><button class="btn" id="'+id+'" type="button">'+esc(t("speichern"))+'</button></div>';}
function devEinstCards(){
  return card(t("konfig"),'<div id="kbody"><div class="empty">…</div></div>'+saveBtn("saveK"),false)+
    card(t("geraet"),'<div id="gbody"><div class="empty">…</div></div>'+saveBtn("saveG"),false)+
    card(t("netz"),'<div id="nbody"><div class="empty">…</div></div>'+saveBtn("saveN"),false)+
    card(t("sicherheit"),'<div class="fields"><div class="wide"><label for="newPw">'+esc(t("newpass"))+'</label>'+
      '<input id="newPw" type="password" autocomplete="new-password" placeholder="'+esc(t("pwHint"))+'"></div></div>'+
      '<div class="btns" style="margin-top:12px"><button class="btn" id="pwSet" type="button">'+esc(t("setpw"))+'</button><button class="btn bad" id="pwClr" type="button">'+esc(t("clearpw"))+'</button></div>'+
      '<div class="hint" style="margin-top:18px">'+esc(t("werkHint"))+'</div><div class="btns" style="margin-top:8px"><button class="btn bad" id="werk" type="button">'+esc(t("werk"))+'</button></div>',false);
}
function devEinstAfter(){
  api("GET","/api/config").then(function(c){D=c;cfgMOwn=false;drawKonfig();drawGeraet();drawNetz();}).catch(function(){
    ["kbody","gbody","nbody"].forEach(function(i){if($(i))$(i).innerHTML='<div class="banner">'+esc(t("offline"))+'</div>';});
  });
}
var ROOMS=["Wohnzimmer","Schlafzimmer","Küche","Esszimmer","Bad","Gäste-WC","Flur","Treppenhaus","Büro","Labor","Kinderzimmer","Keller","Garage","Hauswirtschaftsraum","Dachboden","Garten","Terrasse"];
function roomField(cur,own,key,i){
  var isOwn=own||(cur&&ROOMS.indexOf(cur)<0),at=' data-k="'+key+'" data-i="'+i+'"';
  return '<div><label>'+t(key==="groom"?"mroom":"raum")+'</label><select data-room="1"'+at+'><option value="">'+esc(t("raumKeiner"))+'</option>'+
    ROOMS.map(function(r){return '<option'+(cur===r?' selected':'')+'>'+esc(r)+'</option>';}).join("")+
    '<option value="__own"'+(isOwn?' selected':'')+'>'+esc(t("raumEigen"))+'</option></select>'+
    (isOwn?'<input maxlength="24" placeholder="'+esc(t("raumEigenPh"))+'" value="'+esc(cur)+'"'+at+' style="margin-top:8px">':'')+'</div>';
}
function inp(lbl,key,i,val,ph){return '<div><label>'+t(lbl)+'</label><input maxlength="24" value="'+esc(val)+'" data-k="'+key+'" data-i="'+i+'"'+(ph?' placeholder="'+esc(ph)+'"':'')+'></div>';}
function nmb(lbl,key,i,val,min,max){return '<div><label>'+t(lbl)+'</label><input type="number" min="'+min+'" max="'+max+'" value="'+val+'" data-n="1" data-k="'+key+'" data-i="'+i+'"></div>';}
function sel(lbl,key,i,val,opts){return '<div><label>'+t(lbl)+'</label><select data-n="1" data-k="'+key+'" data-i="'+i+'">'+opts.map(function(o){return '<option value="'+o[0]+'"'+(o[0]===val?' selected':'')+'>'+esc(o[1])+'</option>';}).join("")+'</select></div>';}
function seg(key,i,val,opts){return '<div class="seg" role="radiogroup">'+opts.map(function(o){return '<button type="button" data-k="'+key+'" data-i="'+i+'" data-val="'+o[0]+'" class="'+(val===o[0]?"on":"")+'">'+esc(o[1])+'</button>';}).join("")+'</div>';}
function gwOpts(list){return list.map(function(g,k){return [k,gn(list,k)];}).filter(function(o){return GWX.indexOf(o[0])<0;});}
function chan(i,off,txt,body){return '<div class="card chan'+(off?' off':'')+'"><div class="chan-head"><div class="num">'+(i+1)+'</div><div class="kind" style="flex:1">'+esc(txt)+'</div></div>'+body+'</div>';}
function drawKonfig(){
  var h='<div class="card" style="margin-bottom:14px"><div class="fields">'+inp("ort","name",0,D.name,t("ortPh"))+roomField(D.groom,cfgMOwn,"groom",0)+'</div><div class="hint">'+esc(t("ortHint"))+'</div></div>';
  h+='<div class="section"><h2>'+t("ausgaenge")+'</h2><div class="stack">';
  D.ch.forEach(function(c,i){
    var b=seg("ch.t",i,c.t,[[0,t("aus")],[1,t("schalter")]])+'<div class="fields">'+inp("name","ch.n",i,c.n)+sel("gewerk","ch.g",i,c.g,gwOpts(GW))+roomField(c.r,c.own,"ch.r",i);
    if(c.t===1&&(c.g===13||c.g===16))b+=nmb(c.g===16?"zeitAb":"impuls","ch.lz",i,c.lz,100,3600000);
    else if(c.t===1&&c.g===9)b+=nmb("ventMax","ch.vm",i,c.vm,1,1440).replace("</div>",'<div class="hint">'+esc(t("ventHint"))+'</div></div>');
    h+=chan(i,c.t===0,t("ausgaenge"),b+'</div>');
  });
  h+='</div></div><div class="section"><h2>'+t("eing")+'</h2><div class="card" style="margin-bottom:14px"><div class="fields">'+nmb("haltezeit","hold",0,D.hold,100,5000)+
    sel("langdruck","longRelease",0,D.longRelease?1:0,[[0,t("langNachZeit")],[1,t("langLoslassen")]])+'</div></div><div class="stack">';
  D.in.forEach(function(c,i){
    var fix=c.t>=3&&c.g===16;
    var b=seg("art",i,c.t>=3?3:c.t,[[0,t("aus")],[1,t("schalter")],[3,t("taster")]]);
    if(c.t>=3&&!fix)b+=seg("in.t",i,c.t,[[3,t("einzel")],[4,t("mehrfach")]]);
    if(fix)b+='<div class="hint">'+esc(t("gestenFest"))+'</div>';
    if(c.t)b+='<label>'+t("kopplung")+'</label>'+seg("link",i,c.l?1:0,[[1,t("kGeraet")],[0,t("kHa")]])+'<div class="hint" style="margin:0 0 10px">'+esc(t(!c.l?"kHintAus":c.t===4||fix?"kHintMehr":"kHintAn"))+'</div>';
    b+='<div class="fields">'+inp("name","in.n",i,c.n)+sel("gewerk","in.g",i,c.g,gwOpts(GWI))+'</div>';
    h+=chan(i,c.t===0,t("eingang")+" "+(i+1),b);
  });
  $("kbody").innerHTML=h+'</div></div>';
}
function drawGeraet(){
  $("gbody").innerHTML='<div class="fields">'+sel("pon","pon",0,D.pon,[[0,t("aus")],[1,t("an")],[2,t("letzter")]])+'</div><div class="hint" style="margin-bottom:12px">'+esc(t("ponHint"))+'</div>';
}
function put(key,i,v){
  var k=key.split(".");
  if(key==="longRelease")D[key]=!!v;
  else if(k.length===2)D[k[0]][i][k[1]]=v;
  else D[key]=v;
}
document.addEventListener("click",function(e){
  var b=e.target.closest("button[data-k]");
  if(!b||!D)return;
  var i=+b.dataset.i,v=+b.dataset.val,k=b.dataset.k;
  if(k==="link")D.in[i].l=v===1;
  else if(k==="art")D.in[i].t=v;
  else put(k,i,v);
  drawKonfig();
});
document.addEventListener("change",function(e){
  var el=e.target;
  var k=el.dataset&&el.dataset.k;
  if(!k||!D||el.tagName==="BUTTON")return;
  var i=+el.dataset.i,v=el.value;
  if(el.dataset.room){
    var own=v==="__own";
    if(k==="groom")cfgMOwn=own;else D[k.split(".")[0]][i].own=own;
    put(k,i,own?"":v);drawKonfig();return;
  }
  if(el.dataset.n){v=+v||0;if(el.min)v=Math.min(+el.max,Math.max(+el.min,v));}
  put(k,i,v);
  if(k==="ch.g"||k==="in.g")drawKonfig();
});
function save(btn,body){
  $(btn).disabled=true;
  api("POST","/api/config",body).then(function(){setBrand(D);toast(t("gespeichert"));}).catch(bad).then(function(){$(btn).disabled=false;});
}
function saveKonfig(){
  var b={name:D.name,groom:D.groom,hold:D.hold,longRelease:D.longRelease,
    ch:D.ch.map(function(c){return {t:c.t,n:c.n,g:c.g,lz:c.lz,vm:c.vm,r:c.r};}),
    "in":D.in.map(function(c){return {t:c.t,n:c.n,g:c.g,r:c.r,l:c.l};})};
  save("saveK",b);
}
function drawNetz(){
  var n=D.net,pw=function(has){return esc(t(has?"gespeichertPw":"leerPw"));};
  var f=function(id,l,v,x){return '<div><label for="'+id+'">'+t(l)+'</label><input id="'+id+'" value="'+esc(v)+'" autocomplete="off" autocapitalize="off"'+(x||"")+'></div>';};
  var p=function(id,l,has){return '<div><label for="'+id+'">'+t(l)+'</label><input id="'+id+'" type="password" placeholder="'+pw(has)+'" autocomplete="new-password"></div>';};
  var s=function(l,c){return '<div class="section"><h2>'+t(l)+'</h2><div class="card"><div class="fields">'+c+'</div></div></div>';};
  $("nbody").innerHTML=s("wlan1",f("ssid1","ssid",n.ssid1)+p("pass1","passwort",n.hasPass1)+wlanSuche("ssid1","pass1"))+s("wlan2",f("ssid2","ssid",n.ssid2)+p("pass2","passwort",n.hasPass2)+wlanSuche("ssid2","pass2"))+
    s("mqtt",f("host","host",n.host)+f("port","port",n.port,' type="number" min="1" max="65535"')+f("user","benutzer",n.user)+p("mpass","mqttPass",n.hasMqttPass));
}
function saveNetz(){
  $("saveN").disabled=true;
  api("POST","/api/network",{ssid1:$("ssid1").value,pass1:$("pass1").value,ssid2:$("ssid2").value,pass2:$("pass2").value,
    host:$("host").value,port:+$("port").value||1883,user:$("user").value,mqttPass:$("mpass").value})
    .then(function(){restarting(t("neustart"));}).catch(function(){bad();$("saveN").disabled=false;});
}
function setPw(pw,msg){
  api("POST","/api/password",{pw:pw}).then(function(){$("newPw").value="";toast(t(msg));}).catch(bad);
}
document.addEventListener("click",function(e){
  var id=e.target.id;
  if(id==="saveK")saveKonfig();
  else if(id==="saveG")save("saveG",{pon:D.pon});
  else if(id==="saveN")saveNetz();
  else if(id==="pwSet"){if($("newPw").value.length<8)toast(t("pwKurz"));else setPw($("newPw").value,"pwset");}
  else if(id==="pwClr")setPw("","pwclr");
  else if(id==="tstAll"){tstHeld=0;tstSend(1,"x");tstSend(2,"x");}
  else if(id==="werk"){if(window.confirm(t("werkWarn")))api("POST","/api/factory?ok=ja").then(function(){restarting(t("neustart"));}).catch(bad);}
});
)HTML";

