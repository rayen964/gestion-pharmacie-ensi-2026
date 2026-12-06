/* Pharmacie de quartier : le navigateur affiche les donnees fournies par le serveur C. */
const MESSAGES = ["", "Opération enregistrée.", "Vente enregistrée (détail dans l'historique).",
  "Saisie invalide.", "Ce code existe déjà.", "Médicament introuvable.", "Stock insuffisant.",
  "Lot déjà périmé.", "Ce lot existe avec une autre date.", "Quantité maximale dépassée.",
  "Mémoire insuffisante : aucun changement.", "Suppression impossible : lots ou historique existants.",
  "ATTENTION : modification non enregistrée sur le disque."];
const PAGES = [["index.html", "Tableau de bord", "accueil"], ["medicaments.html", "Médicaments", "medicaments"],
  ["appro.html", "Approvisionnement", "appro"], ["vente.html", "Vente", "vente"],
  ["historique.html", "Historique", "historique"], ["rapport.html", "Rapport des ventes", "rapport"]];

const $ = (s) => document.querySelector(s);
const page = document.body.dataset.page;
const esc = (s) => String(s).replace(/[&<>"']/g,
  (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
const badge = (niveau, texte) => `<span class="badge ${niveau === "vert" ? "" : niveau}">${esc(texte)}</span>`;

async function api(chemin, requete = "") {
  const r = await fetch("/api/" + chemin + requete);
  if (!r.ok) throw new Error("Erreur " + r.status);
  return r.json();
}

function menu() {
  $("#menu").innerHTML = PAGES.map(([u, t, p]) =>
    `<a href="${u}"${(p === page || (page === "fiche" && p === "medicaments")) ? ' class="actif"' : ""}>${t}</a>`).join("");
}

function message() {
  const n = Number(new URLSearchParams(location.search).get("msg"));
  if (!(n > 0 && n < MESSAGES.length)) return;
  const m = $("#msg");
  m.textContent = MESSAGES[n];
  m.classList.toggle("erreur", n > 2);
  m.hidden = false;
}

/* Remplit les champs des filtres avec les valeurs de l'adresse */
function remplirFiltres() {
  const p = new URLSearchParams(location.search);
  document.querySelectorAll('form[method="get"] [name]').forEach((c) => { c.value = p.get(c.name) || ""; });
}

function carte(titre, valeur) {
  return `<div class="stat"><span>${esc(titre)}</span><strong>${esc(valeur)}</strong></div>`;
}

const pages = {
  async accueil() {
    const d = await api("accueil");
    $("#stats").innerHTML = [["Médicaments", d.meds], ["Lots en stock", d.lots], ["En rupture", d.ruptures],
      ["Lots proches (90 jours)", d.proches], ["Lots périmés", d.perimes], ["Stock au prix d'achat", d.achat],
      ["Stock au prix de vente", d.vente], ["Marge potentielle", d.marge]].map(([t, v]) => carte(t, v)).join("");
    if (d.inconnues) $("#inconnues").textContent = `${d.inconnues} unité(s) sans prix d'achat, exclues du coût et de la marge.`;
    $("#alertes").innerHTML = d.alertes.map((a) =>
      `<tr><td>${esc(a.nom)}</td><td>${esc(a.detail)}</td><td>${badge(a.niveau, a.etat)}</td></tr>`).join("")
      || '<tr><td colspan="3">Aucune alerte.</td></tr>';
    $("#retrait").hidden = d.perimes === 0;
    $("#coherence").textContent = `Cohérence stock / historique : ${d.anomalies} anomalie(s).`;
    $("#coherence").classList.toggle("erreur", d.anomalies > 0);
  },

  async medicaments() {
    const liste = await api("medicaments", location.search);
    $("#liste").innerHTML = liste.map((m) => {
      const niveau = m.stock === 0 ? "rouge" : m.stock <= m.seuil ? "orange" : "vert";
      return `<tr><td>${m.id}</td><td>${esc(m.nom)}</td><td>${esc(m.categorie)}</td><td>${esc(m.forme)}</td>
        <td>${esc(m.prix)}</td><td>${badge(niveau, m.stock)}</td><td>
        <a class="lien" href="fiche.html?id=${m.id}">Ouvrir</a>
        <form class="grille" method="post" action="/medicaments/supprimer">
          <input type="hidden" name="jeton"><input type="hidden" name="id" value="${m.id}">
          <button class="danger">Supprimer</button></form></td></tr>`;
    }).join("") || '<tr><td colspan="7">Aucun médicament.</td></tr>';
  },

  async fiche() {
    const m = await api("fiche", location.search);
    if (!m.ok) { $("#fiche").closest(".carte").innerHTML = '<p class="msg erreur">Médicament introuvable.</p>'; return; }
    $("#titre").textContent = `Fiche ${m.id} : ${m.nom}`;
    for (const c of ["id", "nom", "categorie", "forme", "prix", "seuil"]) $("#fiche")[c].value = m[c];
    $("#lots").innerHTML = m.lots.map((l) => `<tr><td>${esc(l.numero)}</td><td>${l.quantite}</td>
      <td>${esc(l.peremption)}</td><td>${esc(l.cout)}</td>
      <td>${badge(l.niveau, l.niveau === "rouge" ? "Périmé" : l.niveau === "orange" ? "Bientôt périmé" : "Valide")}</td></tr>`).join("")
      || '<tr><td colspan="5">Aucun lot en stock.</td></tr>';
  },

  async choixMedicament() {
    const liste = await api("medicaments");
    document.querySelectorAll(".choix").forEach((s) => {
      s.innerHTML = liste.map((m) => `<option value="${m.id}">${m.id} - ${esc(m.nom)} (stock ${m.stock})</option>`).join("");
    });
  },
  appro() { return pages.choixMedicament(); },
  vente() { return pages.choixMedicament(); },

  async historique() {
    const liste = await api("historique", location.search);
    $("#mouvements").innerHTML = liste.map((v) => `<tr><td>${esc(v.date)}</td><td>${esc(v.type)}</td>
      <td>${esc(v.nom)}</td><td>${esc(v.lot)}</td><td>${v.quantite}</td><td>${esc(v.montant)}</td></tr>`).join("")
      || '<tr><td colspan="6">Aucun mouvement.</td></tr>';
  },

  async rapport() {
    const d = await api("rapport", location.search);
    $("#stats").innerHTML = carte("Chiffre d'affaires", d.ca);
    $("#top").innerHTML = d.top.map((t, i) => `<tr><td>${i + 1}</td><td>${esc(t.nom)}</td>
      <td>${t.unites}</td><td>${esc(t.montant)}</td></tr>`).join("") || '<tr><td colspan="4">Aucune vente.</td></tr>';
  },
};

(async function demarrer() {
  menu();
  message();
  remplirFiltres();
  try {
    await pages[page]();
    /* Jeton de securite : ajoute a tous les formulaires d'ecriture */
    const { jeton } = await api("session");
    document.querySelectorAll('input[name="jeton"]').forEach((i) => { i.value = jeton; });
  } catch (e) {
    const m = $("#msg");
    m.textContent = "Impossible de joindre le serveur : lancez le programme C (make web).";
    m.classList.add("erreur");
    m.hidden = false;
  }
})();
