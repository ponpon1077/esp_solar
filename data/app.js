"use strict";

const icon = document.getElementById("wifi");
const bars = document.querySelectorAll("#wifi .wifi-bar");
const ssidElement = document.getElementById("wifi-ssid");
const ipElement = document.getElementById("wifi-ip");

const wifiList = document.getElementById("wifi-list");
const scanButton = document.getElementById("wifi-scan");
const networksElement = document.getElementById("wifi-networks");
const messageElement = document.getElementById("wifi-message");

const connectForm = document.getElementById("wifi-connect-form");
const selectedSsidElement = document.getElementById("selected-ssid");
const passwordInput = document.getElementById("wifi-password");
const cancelButton = document.getElementById("wifi-cancel");

let scanInProgress = false;


document.querySelectorAll(".toggle-button").forEach((element) => {
  element.addEventListener("click", () => {
      const input = element.previousElementSibling;
      if (!input || input.tagName !== "INPUT") return;

      const devientOpen = element.classList.contains("closed");
      element.classList.toggle("open");
      element.classList.toggle("closed");

      input.type = devientOpen ? "password" : "text";
      
  });
});


let connectedSsid = "";

function setSignalLevel(level) {
  bars.forEach((bar, index) => {
    bar.style.backgroundColor = index < level ? "#22a447" : "#bbb";
  });
}

function setMessage(text) {
  messageElement.textContent = text;
}

async function updateWifi() {
    if (scanInProgress) return;
    
    try {
    const modeResponse = await fetch("/api/wifi/mode", {
      cache: "no-store"
    });

    if (!modeResponse.ok) {
      throw new Error("Mode Wi-Fi indisponible");
    }

    const modeData = await modeResponse.json();

    if (modeData.mode === "AP") {
      connectedSsid = "";
      setSignalLevel(0);
      ssidElement.textContent = "Mode point d’accès";
      ipElement.textContent = "—";
      icon.setAttribute("aria-label", "Wi-Fi en mode point d’accès");
      return;
    }

    const response = await fetch("/api/wifi", {
      cache: "no-store"
    });

    if (!response.ok) {
      throw new Error("Informations Wi-Fi indisponibles");
    }

    const data = await response.json();

    connectedSsid = data.ssid || "";
    ssidElement.textContent = connectedSsid || "Inconnu";
    ipElement.textContent = data.ip || "Inconnue";

    const rssi = Number(data.rssi);
    const level = rssi >= -60 ? 4
      : rssi >= -70 ? 3
      : rssi >= -80 ? 2
      : 1;

    setSignalLevel(level);
    icon.setAttribute(
      "aria-label",
      `Wi-Fi connecté : ${connectedSsid || "Inconnu"}`
    );
  } catch (error) {
    setSignalLevel(0);
    ssidElement.textContent = "Indisponible";
    ipElement.textContent = "Indisponible";
    icon.setAttribute("aria-label", "Wi-Fi indisponible");
    console.error("Mise à jour Wi-Fi impossible :", error);
  }
}

async function scanNetworks() {
    if (scanInProgress) return;
    scanInProgress = true;
    scanButton.disabled = true;
    scanButton.classList.add("scanning");
    scanButton.setAttribute("aria-busy", "true");
    networksElement.textContent = "Recherche des réseaux…";
    setMessage("");
    

  connectForm.hidden = true;
  passwordInput.value = "";

  try {
    const response = await fetch("/api/wifi/scan", {
      cache: "no-store"
    });

    if (!response.ok) {
      throw new Error(`Erreur HTTP ${response.status}`);
    }

    const networks = await response.json();
    networksElement.replaceChildren();

    if (!Array.isArray(networks) || networks.length === 0) {
      networksElement.textContent = "Aucun réseau détecté.";
      return;
    }

    for (const network of networks) {
      const ssid = typeof network.ssid === "string" ? network.ssid : "";
      const rssi = typeof network.rssi === "number"
        ? `${network.rssi} dBm`
        : "signal inconnu";

      const button = document.createElement("button");
      button.type = "button";
      button.className = "wifi-network";
      button.textContent = ssid
        ? `${ssid} — ${rssi}`
        : "(réseau masqué)";
      button.disabled = ssid.length === 0;

      if (ssid === connectedSsid) {
        button.classList.add("connected-network");
      }

      button.addEventListener("click", () => {
        selectedSsidElement.textContent = ssid;
        connectForm.hidden = false;
        passwordInput.value = "";
        setMessage("");
        passwordInput.focus();
      });

      networksElement.appendChild(button);
    }
  } catch (error) {
    networksElement.textContent = "Impossible de rechercher les réseaux.";
    console.error("Scan Wi-Fi impossible :", error);
  } finally {
 scanInProgress = false;
      scanButton.disabled = false;
    scanButton.classList.remove("scanning");
      scanButton.removeAttribute("aria-busy");
      updateWifi();
  }
}


// Ouvre la liste et lance automatiquement le scan.
// Les clics dans la liste elle-même ne la referment pas.
icon.addEventListener("click", (event) => {
  if (event.target.closest("#wifi-list")) {
    return;
  }

  const opening = wifiList.hidden;
  wifiList.hidden = !opening;

  if (opening) {
    scanNetworks();
  }
});

// Le bouton permet de relancer le scan manuellement.
scanButton.addEventListener("click", scanNetworks);

// Envoie le réseau sélectionné et son mot de passe à l’ESP32.
connectForm.addEventListener("submit", async (event) => {
  event.preventDefault();

  const ssid = selectedSsidElement.textContent;
  const password = passwordInput.value;

  if (!ssid) {
    setMessage("Sélectionne d’abord un réseau.");
    return;
  }

  const submitButton = connectForm.querySelector(
    'button[type="submit"]'
  );

  submitButton.disabled = true;
  setMessage(`Tentative de connexion à ${ssid}…`);

  try {
    const body = new URLSearchParams();
    body.set("ssid", ssid);
    body.set("password", password);

    const response = await fetch("/api/wifi/connect", {
      method: "POST",
      headers: {
        "Content-Type": "application/x-www-form-urlencoded"
      },
      body: body.toString()
    });

    if (!response.ok) {
      throw new Error(`Erreur HTTP ${response.status}`);
    }

    setMessage(
      "Tentative lancée. La connexion peut prendre quelques secondes."
    );

    // Efface le mot de passe du champ après l’envoi.
    passwordInput.value = "";

    // Actualise les informations de connexion après quelques secondes.
    window.setTimeout(updateWifi, 3000);
    window.setTimeout(updateWifi, 7000);
  } catch (error) {
    setMessage("Impossible de lancer la connexion.");
    console.error("Demande de connexion Wi-Fi échouée :", error);
  } finally {
    submitButton.disabled = false;
  }
});

cancelButton.addEventListener("click", () => {
  connectForm.hidden = true;
  passwordInput.value = "";
  setMessage("");
});

// Mise à jour au chargement, puis périodiquement.
updateWifi();
window.setInterval(updateWifi, 10000);
