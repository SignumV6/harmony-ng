# Harmony-NG – Logitech Original 0.1.0-rc1

Entwicklungs-Testpaket auf Basis v3.1.2. Nur fuer eine bereits mit Harmony-NG 3.1.2 betriebene, per USB-Ethernet und SSH erreichbare Harmony-Touchscreen-Fernbedienung. Nicht fuer den Hub und nicht fuer die Erstinstallation. Die Firmware-Version im RF-Protokoll bleibt 3.1.2. Das Paket ist kein signiertes OTA-Update.

**Vor dem Test:** Alle Jobs des zugehoerigen GitHub-CI-Laufs muessen erfolgreich sein. Fernbedienung laden; direkte USB-Verbindung verwenden. Originales Harmony-NG-v3.1.2-Installationsverzeichnis und die originale Sicherung behalten. Vorhandene aktuelle Konfiguration separat sichern. Keine proprietaeren Grafiken oder Schriftarten werden mitgeliefert; der Renderer nutzt vorhandene Originalgrafiken auf dem Geraet.

## Windows PowerShell

Dieses Paket in ein eigenes Verzeichnis entpacken, nicht ueber C:\HarmonyNG\Remote. Dort im PowerShell-Fenster:

```powershell
Get-Content .\SHA256SUMS.txt | ForEach-Object {
    $parts = $_ -split '  ', 2
    if ((Get-FileHash -LiteralPath $parts[1] -Algorithm SHA256).Hash -ne $parts[0]) {
        throw "Pruefsummenfehler: $($parts[1])"
    }
}
Test-NetConnection 192.168.2.1 -Port 22
python .\deploy_remote.py --ip 192.168.2.1 --check
```

Nur bei erfolgreicher Pruefung (Exitcode 0) und erfolgreichem CI-Lauf:

```powershell
python .\deploy_remote.py --ip 192.168.2.1
```

Dann Einstellungen > Display > Theme > Logitech Original (ggf. Home Layout = THEME). Der vorhandene SSH-Hostkey-Schutz bleibt aktiv; bei einem Hostkey-Konflikt nicht blind zuruecksetzen.

## Rueckkehr zum alten Stand

Das Theme im Einstellungsmenue auf Classic stellen. Falls die neue UI nicht korrekt funktioniert, ueber die vorhandene SSH-Verbindung aus dem unveraenderten v3.1.2-Installationsverzeichnis deploy_remote.py --check und danach deploy_remote.py ausfuehren. Ein Factory Reset ist dafuer nicht erforderlich. Dieser Rollback setzt einen weiterhin funktionierenden USB/SSH-Zugriff voraus.

## Konfiguration

Siehe DEVELOPMENT.md fuer Favoriten, Ziffernblock, Gesten und optionale lokale Schriftarten. Die mitgelieferten PNGs im Verzeichnis previews wurden aus Beispieldaten ohne private Logitech-Dateien gerendert. Sie sind keine Hardware-Screenshots und zeigen Fallback-Grafiken.

Noch offene Unterschiede: siehe DEVELOPMENT.md. Keine Freigabe als stabiler Release ohne echten Geraetetest.
