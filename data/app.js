const icon = document.getElementById("wifi");
const bars = document.querySelectorAll("#wifi .wifi-bar");
const ssidElement = document.getElementById("wifi-ssid");
const ipElement = document.getElementById("wifi-ip");
const wifiList = document.getElementById("wifi-list");
const networksElement = document.getElementById("wifi-networks");

let connectedSsid = "";

async function updateWifi() {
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

      bars.forEach(bar => {
        bar.style.backgroundColor = "#bbb";
      });

      ssidElement.textContent = "Mode point d’accès";
      ipElement.textContent = "—";
      icon.setAttribute("aria-label", "Wi-Fi en mode point d’accès");
      return;
    }

    const response = await fetch("/api/wifi", {
      cache: "no-store"
    });

    if (!response.ok) {
      throw new Error("Réponse Wi-Fi invalide");
    }

    const data = await response.json();

    if (typeof data.rssi !== "number") {
      throw new Error("RSSI invalide");
    }

    connectedSsid = data.ssid || "";
    ssidElement.textContent = connectedSsid || "Inconnu";
    ipElement.textContent = data.ip || "Inconnue";

    const level = data.rssi >= -60 ? 4
      : data.rssi >= -70 ? 3
      : data.rssi >= -80 ? 2
      : 1;

    bars.forEach((bar, i) => {
      bar.style.backgroundColor = i < level ? "#22a447" : "#bbb";
    });

    icon.setAttribute(
      "aria-label",
      `Wi-Fi connecté : ${connectedSsid || "Inconnu"}, ` +
      `IP ${data.ip || "inconnue"}, signal ${data.rssi} dBm`
    );
  } catch {
    connectedSsid = "";

    bars.forEach(bar => {
      bar.style.backgroundColor = "#bbb";
    });

    ssidElement.textContent = "Indisponible";
    ipElement.textContent = "Indisponible";
    icon.setAttribute("aria-label", "Wi-Fi indisponible");
  }
}

icon.addEventListener("click", async () => {
  wifiList.hidden = !wifiList.hidden;

  if (wifiList.hidden) {
    return;
  }

  networksElement.textContent = "Recherche des réseaux…";

  try {
    const response = await fetch("/api/wifi/scan", {
      cache: "no-store"
    });

    if (!response.ok) {
      throw new Error("Échec de la recherche");
    }

    const networks = await response.json();
    networksElement.replaceChildren();

    if (!Array.isArray(networks) || networks.length === 0) {
      networksElement.textContent = "Aucun réseau détecté.";
      return;
    }

    for (const network of networks) {
      const item = document.createElement("div");
      item.className = "wifi-network";

      const isConnected = network.ssid === connectedSsid;
      const ssid = network.ssid || "(réseau masqué)";
      const rssi = typeof network.rssi === "number"
        ? `${network.rssi} dBm`
        : "signal inconnu";

      item.textContent =
        `${isConnected ? "✓ " : ""}${ssid} — ${rssi}`;

      if (isConnected) {
        item.classList.add("connected-network");
      }

      networksElement.appendChild(item);
    }
  } catch {
    networksElement.textContent =
      "Impossible de rechercher les réseaux.";
  }
});

updateWifi();
setInterval(updateWifi, 10000);
