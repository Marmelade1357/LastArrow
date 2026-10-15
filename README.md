# Last Arrow

Burgverteidigung aus der Ich-Perspektive (Unreal Engine 5.8, C++). Du stehst mit Bogen und Pfeilen auf dem Schlosshof und hältst Welle um Welle von Kobolden von deiner Schatztruhe fern. Nach jedem Boss wächst die Burg.

## Features
- Endlose Runs, Burg wächst nach jedem Boss (Mauern, Tore, begehbare Türme, Ecktürme)
- Waffenhändler mit drei Waffenplätzen: Standardbogen, Armbrust, Muskete (Ladestock, Rückstoß) und eine Geheimwaffe über Code
- Karten nach jeder Runde, Goldminen, Türme
- Animierte Kobolde und Bosse
- Server-autoritative Spiellogik, 165 automatische Tests

## Bauen
1. Unreal Engine 5.8 installieren
2. Repository mit **Git LFS** klonen (`git lfs install`, dann `git clone`)
3. `LastArrow.uproject` öffnen oder mit Rechtsklick „Generate Visual Studio project files“

Die Architektur steht in [Docs/Architektur.md](Docs/Architektur.md). Die Quelldateien der 3D-Modelle liegen in `Art/`.
