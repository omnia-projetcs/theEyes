"use strict";
const $ = (selector) => document.querySelector(selector);
const fields = [...document.querySelectorAll("[name]")].filter(el => el.matches("input,select"));
const face = $("#face");
const paris = new Intl.DateTimeFormat("fr-FR", {
  timeZone: "Europe/Paris", hour: "2-digit", minute: "2-digit", hourCycle: "h23"
});
let showing, moodTimer, savedTimer, pending = 0, version = 0, busy = false;

for (const tab of document.querySelectorAll("nav button")) {
  tab.onclick = () => {
    for (const other of document.querySelectorAll("nav button")) {
      other.setAttribute("aria-pressed", String(other === tab));
      $("#" + other.dataset.page).hidden = other !== tab;
    }
  };
}

function message(text) {
  $("#error").hidden = !text;
  $("#error").textContent = text || "";
}
function saved(text) {
  $("#saved").textContent = text;
  clearTimeout(savedTimer);
  savedTimer = setTimeout(() => { $("#saved").textContent = ""; }, 2200);
}
function available(select, options) {
  if (select.dataset.options === JSON.stringify(options)) return;
  select.dataset.options = JSON.stringify(options);
  select.replaceChildren(...Object.entries(options).map(([v, label]) => new Option(label, v)));
}
function metrics(target, rows, empty) {
  const box = $(target);
  const items = rows.filter(([, val]) => val != null);
  if (!items.length) items.push([empty, "", ""]);
  box.replaceChildren(...items.map(([name, value, unit]) => {
    const row = document.createElement("div"), key = document.createElement("span");
    row.className = "metric";
    key.textContent = name;
    row.append(key, value + " " + unit);
    return row;
  }));
}
function range(input) {
  input.nextElementSibling.textContent = input.value === "0" ? "D’origine" : input.value + " %";
}
function display(data, force = false) {
  const s = data.status, o = data.options;
  const online = s.online;
  showing = data;
  $("fieldset").disabled = false;
  $("#connection").classList.toggle("online", online);
  $("#connection").textContent = online ? "Connecté en USB" : "En attente de Bob";
  $("#subtitle").textContent = !online ? "Assistant de bureau" : !s.voice_available ? "Mode audio USB"
    : data.wake ? "En écoute de « Hey Bob »" : "Assistant local · " + s.revision.toUpperCase();
  for (const id of ["microphone", "speaker"]) {
    const el = $("#" + id);
    el.textContent = !online ? "Hors ligne" : s[id] ? "En service" : "Au repos";
    el.classList.toggle("active", Boolean(s[id]));
  }
  $("#meter").hidden = !s.microphone;
  $("#meter").value = s.peak || 0;
  available($("[name=voice]"), Object.fromEntries(Object.entries(data.voices).map(([k, v]) => {
    const name = v.split("-")[1] || v;
    return [k, name[0].toUpperCase() + name.slice(1)];
  })));
  available($("[name=recognition]"), Object.fromEntries(data.models.map(m =>
    [m, m === "whisper-base" ? "Base" : "Large v3 Turbo"])));
  for (const el of fields) {
    if (force || document.activeElement !== el) {
      if (el.type === "checkbox") el.checked = o[el.name];
      else el.value = o[el.name];
      if (el.type === "range") range(el);
    }
    if (el.name === "wake_word") {
      el.disabled = !o.wake_word && (!data.models.includes("whisper-base") || !s.enhanced || !s.voice_available);
    }
  }
  face.className = "glass " + o.eyes;
  $("#alarm").textContent = s.alarm_pending ? "Réglage en attente" : s.alarm == null ? "Réveil indisponible"
    : s.alarm ? "Réveil à " + paris.format(s.alarm * 1000) : "Aucune alarme";
  $("#cancel").hidden = !s.alarm;
  for (const el of document.querySelectorAll("#schedule input, #schedule button, #cancel")) {
    el.disabled = !online || s.alarm_pending;
  }
  if (!$("#time").value) $("#time").value = s.alarm ? paris.format(s.alarm * 1000) : "07:30";
  metrics("#stats", o.reactions ? [["Mémoire utilisée", s.ram, "%"], ["Charge GPU", s.gpu, "%"],
    ["Température GPU", s.temperature, "°C"]] : [], o.reactions ? "Mesures en attente" : "Réactions au PC désactivées");
  metrics("#timing", [["Transcription", s.asr, "s"], ["Génération", s.generation, "s"],
    ["Synthèse au premier bloc", s.first_block, "s"], ["Coupures du flux vocal", s.underruns, ""], ["Durée avec lecture", s.total, "s"]], "Aucune réponse mesurée");
  message(s.error || s.model_error || s.alarm_error || data.wake_error || s.monitor_error ||
    (s.filter_failed && "Le filtre micro est indisponible.") || (online && !s.enhanced && "Le firmware doit être mis à jour."));
}

async function refresh() {
  if (busy || pending || document.hidden) return;
  const seen = version;
  busy = true;
  try {
    const response = await fetch("/api/status", { signal: AbortSignal.timeout(3500) });
    if (!response.ok) throw new Error();
    const data = await response.json();
    if (version === seen) display(data);
  } catch {
    if (version === seen) {
      $("fieldset").disabled = true;
      $("#connection").classList.remove("online");
      $("#connection").textContent = "Service indisponible";
      message("Connexion interrompue. Nouvelle tentative automatique.");
    }
  } finally { busy = false; }
}

let writes = Promise.resolve();
function post(path, value, success) {
  const current = ++version;
  pending++;
  writes = writes.then(async () => {
    try {
      const response = await fetch("/api/" + path, {
        method: "POST", headers: {"Content-Type": "application/json"},
        body: JSON.stringify(value), signal: AbortSignal.timeout(4500)
      });
      const data = await response.json();
      if (!response.ok) throw new Error(data.error || "Enregistrement impossible.");
      if (version === current) {
        display(data, true);
        if (success) saved(success);
      }
    } catch (e) {
      if (showing) display(showing, true);
      message(e.message);
    } finally { pending--; }
  });
}
for (const el of fields) {
  if (el.type === "range") el.oninput = () => range(el);
  el.onchange = () => {
    const value = el.type === "checkbox" ? el.checked : el.type === "range" ? +el.value : el.value;
    post("settings", {[el.name]: value}, "Enregistré");
  };
}
for (const button of document.querySelectorAll("[data-face]")) {
  button.onclick = () => {
    clearTimeout(moodTimer);
    face.dataset.mood = button.dataset.face;
    moodTimer = setTimeout(() => delete face.dataset.mood, 2400);
    if (showing.status.online && showing.status.enhanced) post("face", button.dataset.face);
  };
}
$("#forget").onclick = () => {
  if (confirm("Effacer définitivement les préférences mémorisées par Bob ?")) post("forget", true, "Préférences effacées");
};
$("#cancel").onclick = () => post("alarm", 0);
$("#schedule").onsubmit = (event) => {
  event.preventDefault();
  const target = $("#time").value, now = Date.now();
  // Search real minutes in Paris, including the two occurrences of 02:xx in autumn.
  for (let t = Math.ceil((now + 4000) / 60000) * 60000; t <= now + 48 * 3600000; t += 60000) {
    if (paris.format(t) === target) {
      if (!showing.status.alarm || confirm("Remplacer le réveil actuel ?")) post("alarm", t / 1000);
      return;
    }
  }
  message("Heure indisponible dans les prochaines 48 heures.");
};
refresh();
setInterval(refresh, 2000);
document.addEventListener("visibilitychange", refresh);
