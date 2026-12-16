const icon = document.getElementById("wifi");
const bars = document.querySelectorAll("#wifi .wifi-bar");
const ssidElement = document.getElementById("wifi-ssid");
const ipElement = document.getElementById("wifi-ip");

async function updateWifi() {
  try {
    const response = await fetch("/api/wifi", { cache: "no-store" });

    if (!response.ok) {
      throw new Error("Réponse HTTP invalide");
    }

    const data = await response.json();

    if (typeof data.rssi !== "number") {
      throw new Error("RSSI invalide");
    }

    const level = data.rssi >= -60 ? 4
      : data.rssi >= -70 ? 3
      : data.rssi >= -80 ? 2
      : 1;

    bars.forEach((bar, i) => {
      bar.style.backgroundColor = i < level ? "#22a447" : "#bbb";
    });

    ssidElement.textContent = data.ssid || "Inconnu";
    ipElement.textContent = data.ip || "Inconnue";

    icon.setAttribute(
      "aria-label",
      `Wi-Fi connecté : ${data.ssid || "Inconnu"}, IP ${data.ip || "inconnue"}, signal ${data.rssi} dBm`
    );
  } catch {
    bars.forEach(bar => {
      bar.style.backgroundColor = "#bbb";
    });

    ssidElement.textContent = "Indisponible";
    ipElement.textContent = "Indisponue";

    icon.setAttribute("aria-label", "Wi-Fi indisponible");
  }
}

updateWifi();
setInterval(updateWifi, 10000);
