"use strict";
const $ = (selector) => document.querySelector(selector);
const fields = [...document.querySelectorAll("[name]")].filter(el => el.matches("input,select"));
const face = $("#face");
const paris = new Intl.DateTimeFormat("fr-FR", {
  timeZone: "Europe/Paris", hour: "2-digit", minute: "2-digit", hourCycle: "h23"
});
const calendar = new Intl.DateTimeFormat("fr-FR", {
  timeZone: "Europe/Paris", weekday: "long", day: "numeric", month: "long"
});
const week = [...document.querySelectorAll("#week button")];
let selectedDays = 0, lastAlarm;
function selectDays(days) {
  selectedDays = days;
  week.forEach((button, i) => button.setAttribute("aria-pressed", String(Boolean(days & (1 << i)))));
  $("#repeat").value = [0, 31, 96, 127].includes(days) ? String(days) : "custom";
}
week.forEach((button, i) => button.onclick = () => selectDays(selectedDays ^ (1 << i)));
$("#repeat").onchange = event => selectDays(Number(event.target.value));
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
function intervalOption(seconds) {
  const text = seconds === 0 ? "Sans pause" : seconds % 60 ? seconds + " s" : seconds / 60 + " min";
  return new Option(text, String(seconds));
}
for (const select of document.querySelectorAll("[data-seconds]")) {
  for (const t of [0, 5, 10, 15, 30, 45, 60, 120, 180, 240, 300, 600, 900, 1200, 1800, 2700, 3600]) {
    if (t >= Number(select.dataset.seconds)) select.add(intervalOption(t));
  }
}
const animationSwitches = [];
function animations(data) {
  const s = data.status, o = data.options, extended = Boolean(s.idle_animations);
  $("#arcade").hidden = !s.arcade;
  if (!s.arcade) return;
  const games = $("#games");
  const cat = extended && Boolean(s.clock_cat);
  const extraGames = ["flappy", "quest", "astres", "fractal"];
  const features = [extended, cat, ...extraGames.map(key => extended && Boolean(s[key]))].join("/");
  if (games.dataset.features !== features) {
    games.dataset.features = features;
    $("#clock-cat").hidden = !cat;
    games.className = extended ? "group" : "faces";
    $("#rotation").hidden = $("#overlays").hidden = !extended;
    for (const list of [games, $("#seasons"), $("#visitors"), $("#cat")]) list.replaceChildren();
    animationSwitches.length = 0;
    const catalog = data.animations || [["duel", "Duel"], ["flight", "Escadrille"], ["tower", "Tour des fûts"]];
    catalog.forEach(([key, title], index) => {
      if (key === "cat" && !cat) return;
      if (extraGames.includes(key) && !(extended && s[key])) return;
      if (!extended && !["duel", "flight", "tower"].includes(key)) return;
      const play = document.createElement("button");
      play.type = "button";
      play.textContent = title;
      play.dataset.game = key;
      play.setAttribute("aria-label", "Voir sur Bob · " + title);
      if (!extended) return games.append(play);
      const row = document.createElement("div"), thumb = document.createElement("span");
      row.className = "animation";
      thumb.className = "thumb";
      thumb.style.setProperty("--frame", index);
      play.prepend(thumb);
      const toggle = document.createElement("input");
      toggle.type = "checkbox";
      toggle.setAttribute("role", "switch");
      toggle.setAttribute("aria-label", title + " en veille");
      animationSwitches[index] = toggle;
      toggle.onchange = () => {
        const idle_mask = animationSwitches.reduce((bits, el, i) =>
          el.checked ? bits | (1 << i) : bits & ~(1 << i), showing.options.idle_mask);
        post("settings", {idle_mask}, "Enregistré");
      };
      row.append(play, toggle);
      const list = index < 7 || extraGames.includes(key) ? games
        : key === "cat" ? $("#cat") : index < 11 ? $("#seasons") : $("#visitors");
      list.append(row);
    });
  }
  animationSwitches.forEach((el, i) => { el.checked = Boolean(o.idle_mask & (1 << i)); });
  for (const btn of document.querySelectorAll("[data-game]:not([data-game=stop])")) {
    btn.setAttribute("aria-pressed", String(btn.dataset.game === (s.preview || s.automatic)));
  }
  if (extended) {
    const mask = animationSwitches.reduce((bits, el, i) => bits | (o.idle_mask & (1 << i)), 0);
    const fields = [mask, o.idle_delay, o.idle_pause, o.season_interval, o.visitor_interval];
    if (cat) fields.push(o.cat_interval);
    const settings = fields.join(" ");
    $("#rotation-status").textContent = settings !== s.idle_settings ? "Synchronisation avec Bob…"
      : games.querySelector("input:checked") ? "En veille, les jeux activés défilent à tour de rôle."
      : "Aucun jeu automatique. Les aperçus restent disponibles.";
  }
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
      else {
        const value = o[el.name];
        if (el.hasAttribute("data-seconds") && value != null && !el.querySelector('[value="' + value + '"]'))
          el.add(intervalOption(value));
        el.value = value;
      }
      if (el.type === "range") range(el);
    }
    if (el.name === "wake_word") {
      el.disabled = !o.wake_word && (!data.models.includes("whisper-base") || !s.enhanced || !s.voice_available);
    }
  }
  face.className = "glass " + o.eyes;
  $("#alarm").textContent = s.alarm_pending ? "Réglage en attente" : s.alarm == null ? "Réveil indisponible"
    : s.alarm ? "Réveil à " + paris.format(s.alarm * 1000) : "Aucune alarme";
  $("#next-alarm").textContent = s.alarm ? calendar.format(s.alarm * 1000) + " · Paris" : "Heure de Paris";
  $("#weekly").hidden = !s.weekly;
  animations(data);
  $("#cancel").hidden = !s.alarm;
  for (const el of document.querySelectorAll("#schedule input, #schedule button, #schedule select, #cancel")) {
    el.disabled = !online || s.alarm_pending;
  }
  const key = [s.alarm, s.alarm_days, s.weekly].join("/");
  if (online && !s.alarm_pending && s.alarm != null && key !== lastAlarm) {
    lastAlarm = key;
    $("#time").value = s.alarm ? paris.format(s.alarm * 1000) : "07:30";
    selectDays(s.alarm_days || 0);
  }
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
    const value = el.type === "checkbox" ? el.checked
      : el.type === "range" || el.hasAttribute("data-seconds") ? Number(el.value) : el.value;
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
$("#arcade").onclick = event => {
  const button = event.target.closest("[data-game]");
  if (button) post("arcade", button.dataset.game, "Demande envoyée");
};
$("#schedule").onsubmit = (event) => {
  event.preventDefault();
  const target = $("#time").value, now = Date.now();
  if (showing.status.alarm && !confirm("Remplacer le réveil actuel et sa répétition ?")) return;
  if (selectedDays && showing.status.weekly) {
    post("alarm", { time: target, days: selectedDays });
    return;
  }
  // Search real minutes in Paris, including the two occurrences of 02:xx in autumn.
  for (let t = Math.ceil((now + 4000) / 60000) * 60000; t <= now + 48 * 3600000; t += 60000) {
    if (paris.format(t) === target) {
      post("alarm", t / 1000);
      return;
    }
  }
  message("Heure indisponible dans les prochaines 48 heures.");
};
refresh();
setInterval(refresh, 2000);
document.addEventListener("visibilitychange", refresh);
