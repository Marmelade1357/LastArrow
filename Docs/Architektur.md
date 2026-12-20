# LastArrow – Architektur & Gameplay-Design

Das Projekt ist aktuell ein reines Blueprint-Projekt: Third-Person-Template, UE 5.8, kein `Source/`-Ordner. Das Plugin **GameplayStateTree** ist bereits aktiv, die Enten-KI nutzt deshalb StateTree statt Behavior Trees.

**Spielziel:** Überlebe so viele Wellen wie möglich. Es gibt **kein Siegesende**. Ein Run endet nur, wenn die **Schatzkammer leer** ist. Die erreichte Welle ist die Punktzahl (Bestwert im Spielstand). Mit den Federn aus jedem Run kauft man dauerhafte Upgrades und kommt beim nächsten Mal weiter.

**Rahmen:** Zunächst ein Einzelspielerspiel, aber **von Anfang an mehrspielerfähig gebaut** (Koop für bis zu 4 Spieler, siehe Abschnitt 5). Es gibt **kein eigenes Backend und kein LLM** im Spiel. Die „KI“ ist klassische Spiele-KI: StateTree, NavMesh und Detour Crowd. Fortschritt, Währung und Upgrades liegen in einem lokalen `USaveGame`. Wellen, Preise und Sprüche des Enten-Königs sind feste Daten in DataTables und DataAssets, die im Editor gepflegt werden.

---

# 1. Systemarchitektur & Klassenübersicht

**Grundsatz:** Alles, was oft läuft (Pfeile, Treffer, Effekte, Spawning, Zielsuche), ist in C++. Blueprints übernehmen Darstellung und Balancing: Meshes, Niagara, Sounds, UI und Kindklassen mit Werten. C++ ruft die Blueprints über `BlueprintImplementableEvent` auf.

```
Source/LastArrow/
├── Core/
│   ├── LAGameMode            Ablauf des Runs (Start, Ende bei leerer Schatzkammer), Belohnung am Ende
│   ├── LAGameState           (repliziert) Wellennummer, Wellenzustand, Gold in der Schatzkammer
│   ├── LAPlayerState         (repliziert) Bogenwerte des Spielers, Kills, Federn des laufenden Runs
│   ├── LAGameInstance        hält die Subsysteme am Leben
│   └── LATypes.h             Enums (ELAElement, ELAWaveState), gemeinsame Structs
├── Progression/
│   ├── LAProgressionSubsystem (GameInstanceSubsystem) Laden/Speichern, Käufe, Rundenbelohnung
│   ├── LAPlayerProfile       USTRUCT: Währung, Upgrade-Stufen, Turm-Upgrades, Bestwerte
│   └── LASaveGame            USaveGame, enthält das Profil und eine SchemaVersion
├── Data/
│   ├── LADuckTypeData        (PrimaryDataAsset) Werte und Klasse je Entenart
│   ├── LAUpgradeDefinition   (PrimaryDataAsset) Stufen mit Preis und Stat-Modifikatoren
│   ├── LAWaveTypes.h         FLAWaveDefinition, FLASpawnGroup (DataTable-Zeilen)
│   └── LATauntTypes.h        FLATauntRow
├── Combat/
│   ├── LACombatTarget        (Interface) GetHealth(), GetStatus(), IsAlive()
│   ├── LAHealthComponent     HP, Schaden, OnDied, OnHealthChanged
│   ├── LAStatusEffectComp    Brennen als DoT, später auch Slow/Stun; läuft per Timer statt Tick
│   ├── LACombatLibrary       ApplyArrowHit(), ChainLightning()
│   └── LADamageTypes.h       FLAArrowPayload, FLADamageEvent
├── Weapons/
│   ├── LABowComponent        Schnellschuss/Spannen, Zielen (ADS), Multishot-Fächer, Werte aus den Upgrades
│   ├── LAArrowProjectile     ProjectileMovement, Ricochet, Rückgabe an den Pool
│   └── LAProjectilePool      (WorldSubsystem) wiederverwendete Pfeile
├── Enemies/
│   ├── LADuckBase            ACharacter, implementiert LACombatTarget
│   ├── LADuckAIController    DetourCrowd + StateTree
│   ├── LAEnemyLane           Spline-Pfad vom Spawnpunkt zum Tor
│   ├── LAEnemyRegistry       (WorldSubsystem) Liste lebender Enten, ersetzt GetAllActorsOfClass
│   └── StateTree/            Tasks: FollowLane, AttackStructure, StealGold, Escape, RangedAttack
├── Castle/
│   ├── LATreasureVault       die Schatzkammer; ihr Goldbestand ist die globale Lebensleiste
│   ├── LAGoldPile            fallengelassene Beute, die zur Kammer zurückfliegt
│   ├── LADefenseStructure    Tor oder Mauersegment mit HP und NavModifier
│   ├── LAArcherTower         Slots, TowerId (FName, stabiler Schlüssel im Spielstand)
│   ├── LAArcherUnit          einfacher Actor ohne CharacterMovement
│   └── LATargetingComponent  Zielwahl per Timer (Standard: Beuteträger zuerst, sonst die Ente, die der Kammer am nächsten ist)
└── Waves/
    ├── LAWaveManager         Zustandsmaschine und Spawn-Zeitplan
    ├── LAWaveProvider        liefert Wellen aus DT_Waves, danach Endlos-Skalierung
    └── LATauntSubsystem      gewichtete Auswahl der Sprüche nach Kategorie und Welle
```

**Abhängigkeiten in `LastArrow.Build.cs`:**
```csharp
PublicDependencyModuleNames.AddRange(new[] {
    "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
    "AIModule", "NavigationSystem", "StateTreeModule", "GameplayStateTreeModule",
    "Niagara", "GameplayTags", "UMG"
});
```
Kein `HTTP`, kein `Json`: Das Spiel kommuniziert mit nichts außerhalb des Rechners.

**Warum nicht GAS?** Das Gameplay Ability System würde passen, ist für diesen Umfang aber zu schwer. Die eigenen Komponenten oben sind schlanker und werden **direkt repliziert gebaut** (Abschnitt 5). Damit ist Koop auch ohne GAS möglich. GAS lohnt sich erst, wenn viele aktive Fähigkeiten mit Vorhersage auf dem Client dazukommen.

---

# 2. Spielstand & Datenmanagement

## 2.1 Was wo liegt

| Daten | Ort | Wer ändert sie |
|---|---|---|
| Währung (Federn), Upgrade-Stufen, Turm-Upgrades, Bestwelle | `ULASaveGame` (lokale Datei) | `ULAProgressionSubsystem` |
| Upgrade-Wirkung **und Preise** | `ULAUpgradeDefinition` (DataAsset) | Designer im Editor |
| Entenarten | `ULADuckTypeData` (DataAsset) | Designer |
| Wellen | `DT_Waves` (DataTable) | Designer |
| Sprüche des Enten-Königs | `DT_Taunts` (DataTable) + StringTable | Designer |
| Laufender Run (Welle, Gold in der Kammer, Run-Federn) | `ALAGameState` | Gameplay, wird nicht gespeichert |

**Eine Stelle schreibt den Spielstand:** Nur `ULAProgressionSubsystem` ändert das Profil. UI und Gameplay rufen dessen Funktionen auf und hören auf `OnProfileChanged`. So gibt es keine verstreuten Schreibzugriffe auf Währung oder Stufen.

## 2.2 Profil & SaveGame

```cpp
USTRUCT(BlueprintType)
struct FLATowerState
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, BlueprintReadOnly) TMap<FName, int32> Upgrades; // "Archers" -> 2
};

USTRUCT(BlueprintType)
struct FLAPlayerProfile
{
    GENERATED_BODY()
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 Feathers = 0;
    UPROPERTY(SaveGame, BlueprintReadOnly) TMap<FName, int32> BowUpgrades;    // "Multishot" -> 2
    UPROPERTY(SaveGame, BlueprintReadOnly) TMap<FName, FLATowerState> Towers; // "Tower_North" -> …
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 BestWave = 0;

    int32 GetBowLevel(FName Id) const { const int32* L = BowUpgrades.Find(Id); return L ? *L : 0; }
};

UCLASS()
class ULASaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    static constexpr int32 CurrentSchemaVersion = 1;
    UPROPERTY() int32 SchemaVersion = CurrentSchemaVersion;
    UPROPERTY() FLAPlayerProfile Profile;
};
```

- **Schlüssel sind `FName`-IDs** (`"Multishot"`, `"Tower_North"`), keine Asset-Pfade und keine Actor-Namen. Umbenannte oder verschobene Assets machen so keinen Spielstand kaputt.
- **Turm-IDs:** Jeder `ALAArcherTower` bekommt eine `UPROPERTY(EditInstanceOnly) FName TowerId`. Der Actor-Name ist als Schlüssel ungeeignet, weil er sich beim Duplizieren oder Umbenennen ändert.
- **SchemaVersion:** Beim Laden migriert `ULAProgressionSubsystem` ältere Stände Schritt für Schritt (`if (Version < 2) { … }`). Unbekannte Upgrade-IDs werden beim Laden verworfen und geloggt.
- **Speichern** per `UGameplayStatics::AsyncSaveGameToSlot` nach jedem Kauf und am Rundenende. Ein Slot (`"Profile_0"`) reicht; mehrere Profile sind später nur ein anderer Slotname.

## 2.3 Ablauf beim Spielstart

```
GameInstance::Init
  └─ ProgressionSubsystem::Initialize
       └─ LoadOrCreate()   → Profil aus Slot laden (oder neues Profil), migrieren, OnProfileChanged
Hauptmenü / Shop
  └─ ProgressionSubsystem::TryPurchaseBowUpgrade(...)   → prüft, zieht ab, speichert
Level-Start
  └─ BowComponent / ArcherTower lesen das Profil → FLABowStats / Turmwerte (einmal berechnet)
Run-Ende (Schatzkammer leer)
  └─ GameMode → ProgressionSubsystem::CommitRunResult(Welle, Runden-Federn)
```

## 2.4 Wellen-Daten

`DT_Waves` ist die einzige Quelle. Die Tabelle enthält etwa 20 handgebaute Wellen (Einführung der Entenarten, Bosswellen). `ULAWaveProvider::BuildWave(N, Out)` liefert Zeile N und **liefert immer eine Welle**: Nach der letzten Zeile skaliert der Endlosmodus die letzte Welle hoch (`HealthGrowthPerWave`, `CountGrowthPerWave` als Einstellungen am Provider).

- Die Zeilen verweisen über **`DuckTypeId`** (`"Tank"`) auf `ULADuckTypeData`, nicht direkt auf Klassen. Neue Entenarten brauchen so nur ein neues DataAsset.
- Ein **Editor-Validator** (`IsDataValid` am DataTable-Struct) meldet unbekannte IDs, `Count <= 0` und leere Wellen schon beim Speichern im Editor, nicht erst zur Laufzeit.

## 2.5 Sprüche des Enten-Königs

Die Sprüche sind **vorgeschriebene Texte** in einer DataTable, keine generierten Texte.

```cpp
USTRUCT(BlueprintType)
struct FLATauntRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Category;   // Early, Elite, Boss, PlayerLowHP …
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Text;       // aus einer StringTable → lokalisierbar
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MinWave = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float Weight = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<USoundBase> VoiceLine;
};
```
`ULATauntSubsystem::PickTaunt(Category, Wave)` zieht gewichtet zufällig unter den Zeilen mit passender Kategorie und `MinWave <= Wave` und merkt sich die letzten N Sprüche, damit sich nichts sofort wiederholt.

---

# 3. Gameplay-Logik im Detail

## 3.1 Bogen & Upgrades

**Werte werden einmal pro Runde berechnet, nicht bei jedem Schuss:**
```cpp
USTRUCT(BlueprintType)
struct FLABowStats
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) float FireInterval = 0.35f;     // Nachladen nach jedem Schuss; Schnellfeuer senkt sie
    UPROPERTY(BlueprintReadOnly) float ChargeTime = 0.7f;        // bis voll gespannt; Schnellfeuer senkt sie
    UPROPERTY(BlueprintReadOnly) float BaseDamage = 25.f;        // Schnellschuss
    UPROPERTY(BlueprintReadOnly) float FullChargeDamageMul = 2.5f;
    UPROPERTY(BlueprintReadOnly) float MinSpeed = 7000.f, MaxSpeed = 14000.f;
    UPROPERTY(BlueprintReadOnly) float MinGravity = 0.3f, MaxGravity = 0.05f; // gespannt = flacher und weiter
    UPROPERTY(BlueprintReadOnly) int32 ArrowCount = 1;           // Multishot
    UPROPERTY(BlueprintReadOnly) float SpreadAngleDeg = 0.f;     // Fächerbreite aus der Hüfte
    UPROPERTY(BlueprintReadOnly) float AdsSpreadScale = 0.4f;    // beim Zielen wird der Fächer enger
    UPROPERTY(BlueprintReadOnly) int32 Ricochets = 0;
    UPROPERTY(BlueprintReadOnly) float RicochetRadius = 900.f;
    UPROPERTY(BlueprintReadOnly) float BurnDps = 0.f, BurnDuration = 0.f;
    UPROPERTY(BlueprintReadOnly) int32 ChainJumps = 0;
    UPROPERTY(BlueprintReadOnly) float ChainDamage = 0.f;
};
```
`ULAUpgradeDefinition` (DataAsset) enthält pro Stufe eine Liste `TArray<FLAStatModifier>` mit `{Stat, Op(Add|Multiply), Value}`. Der Rechner wendet zuerst alle Add- und dann alle Multiply-Modifikatoren an. Designer balancieren damit komplett im Editor. Die **Preise** stehen pro Stufe im selben DataAsset (siehe 4.5).

| Upgrade | Wirkung pro Stufe (Vorschlag) |
|---|---|
| Schnellfeuer | `FireInterval × 0.88`, `ChargeTime × 0.88` (Stufe 5: 0,18 s / 0,37 s) |
| Multishot | `ArrowCount +1`, `SpreadAngleDeg +6` (max. 5 Pfeile) |
| Ricochet | `Ricochets +1`, Schaden ×0.75 pro Abpraller |
| Feuer | `BurnDps +8`, `BurnDuration 4 s`; Brennen wird erneuert, nicht gestapelt |
| Blitz | `ChainJumps +1`, `ChainDamage +10` |

**Feuer und Blitz:** Mein Vorschlag ist eine **wechselbare Element-Sehne** (Taste 1/2/3), statt beide Elemente gleichzeitig zu aktivieren. Das ist taktisch interessanter (Feuer gegen Tanks, Blitz gegen Gruppen von Speed-Enten) und leichter zu balancieren.

## 3.1a Steuerung & Schussgefühl

**Ziel:** Der Bogen spielt sich wie eine Shooter-Waffe mit Aufladung. Ein kurzer Klick schießt **sofort**. Wer die Taste hält, **spannt** den Bogen für mehr Schaden und Reichweite. Es gibt keine Mindest-Spannzeit und keine Strafe fürs Halten.

| Eingabe | Aktion |
|---|---|
| Linke Maustaste antippen | **Schnellschuss:** sofort, Grundschaden, mittlere Reichweite |
| Linke Maustaste halten → loslassen | **Gespannter Schuss:** Schaden, Tempo und Reichweite steigen mit der Spannung |
| Rechte Maustaste (halten) | Zielen (ADS): FOV 90 → 70, Empfindlichkeit × 0,7, Multishot-Fächer × `AdsSpreadScale` |
| 1 / 2 / 3 | Element-Sehne: Normal / Feuer / Blitz |
| Shift | Sprinten (Spannen bricht den Sprint ab) |

**Spannung `Charge`** (0 → 1 über `ChargeTime`, Kurve leicht ease-out, damit die erste Hälfte schnell kommt):

| | Schnellschuss (0 %) | Voll gespannt (100 %) |
|---|---|---|
| Schaden | 25 | 62 (× 2,5) |
| Tempo | 7000 uu/s | 14000 uu/s |
| Schwerkraft | 0,3 (Pfeil fällt ab ~50 m spürbar) | 0,05 (fast gerade bis ~150 m) |
| Bonus | – | „Volltreffer“: +20 % Schaden, Glanz am Pfeil und eigener Sound |

Das ergibt eine klare Entscheidung im Kampf: **Schnellschüsse gegen Gruppen naher Speed-Enten, gespannte Schüsse gegen Tanks, Kopftreffer auf Distanz und fliehende Beuteträger.** Multishot und Elemente gelten für beide Schussarten; alle Pfeile eines Fächers bekommen dieselbe Spannung.

**Warum es sich trotzdem leicht anfühlt:**
- **Keine Verzögerung beim Antippen:** Das Spannen beginnt beim Drücken, der Schuss fällt beim Loslassen. Ein Tipp ist einfach ein Schuss mit Spannung ≈ 0. Es gibt keine Schwelle „Tipp oder Halten“, die den Schuss verzögert.
- **Eingabepuffer:** Wird während des Nachladens (`FireInterval`) gedrückt und gehalten, beginnt das Spannen sofort, sobald der Bogen bereit ist. Ein Tipp kurz vor Ende des Nachladens (0,15 s) wird als Schnellschuss nachgeholt.
- **Gespannt halten ohne Nachteil:** Kein Zittern, keine Ausdauer. Man kann voll gespannt auf eine Ente warten. Nur das Lauftempo sinkt beim Spannen leicht (× 0,8).
- **Sichtbare Spannung:** Das Fadenkreuz zieht sich mit der Spannung zusammen und blinkt bei 100 % kurz auf. Das FOV zoomt leicht mit (bis −5°), die Sehne knarrt hörbar.
- **Kein Ballistik-Versatz:** Der Pfeil startet sichtbar am Bogen, fliegt aber **auf den Punkt unter dem Fadenkreuz** (Trace aus der Kamera, siehe 4.3).
- **Großzügige Trefferzone:** Die Overlap-Kapsel der Enten ist etwa 15 % größer als das Mesh. Enten sind kleine Ziele; die Kapsel verhindert frustrierende Fast-Treffer.
- **Kopftreffer:** ×2 Schaden. Weil die große Kapsel zuerst überlappt, prüft der Pfeil beim Overlap mit einem kurzen Trace entlang seiner Flugrichtung gegen das Physics Asset der Ente, welcher Knochen getroffen wurde (`Hit.BoneName == "head"`). Ein Trace pro Treffer ist billig.
- **Rückstoß skaliert mit der Spannung:** Schnellschuss 0,4°, voll gespannt 1,2° Kamera-Kick, der sich in 0,15 s von selbst zurückstellt.

**Trefferfeedback (wichtig für das Shooter-Gefühl):**
- Hitmarker am Fadenkreuz, rot und größer bei Kopftreffer und Kill.
- Treffer-Sound, der beim Spieler abgespielt wird (2D), nicht an der Ente. So hört man Treffer auch auf Distanz.
- Schadenszahlen über der Ente (optional abschaltbar), Feder-Explosion als Niagara-Effekt beim Kill.
- Fadenkreuz zeigt Multishot-Fächer an: kleine Striche je Pfeil, die beim Zielen zusammenrücken.
- Der Spann-Fortschritt ist zusätzlich als dünner Ring ums Fadenkreuz sichtbar.

## 3.2 Wellen-Manager

Zustandsmaschine: `Idle → Intermission → Spawning → InProgress → WaveComplete → Intermission → …` endlos, bis `RunOver` (Schatzkammer leer). Es gibt keinen Siegeszustand.

- Beim Start einer Welle werden alle Spawn-Gruppen in **einen zeitlich sortierten Plan** umgerechnet. Der Plan ist deterministisch, leicht zu debuggen und braucht keine Timer pro Gruppe.
- Mit `MaxAliveDucks` wird gedrosselt: Ist das Limit erreicht, **hält die Wellenuhr an**.
- In der Pause (`Intermission`) werden die Enten-Klassen der nächsten Welle **asynchron vorgeladen** (`FStreamableManager`). So gibt es beim Spawnen kein Ruckeln.
- Endlos: Nach der letzten definierten Welle wird die letzte Welle mit Wachstumsfaktoren hochskaliert. Alle 10 Wellen kommt eine Bosswelle (eigene Zeilen in `DT_Waves`, die zyklisch wiederverwendet werden).

## 3.3 Enten-KI & Pfadfindung

**Bewegung auf zwei Ebenen:**
1. **Grob:** `ALAEnemyLane` mit `USplineComponent` legt die Route fest. Mehrere Lanes ergeben mehrere Angriffspfade. Die Ente läuft per `MoveToLocation` die Spline-Punkte ab, das NavMesh übernimmt das Laufen dazwischen.
2. **Fein:** Der `ALADuckAIController` nutzt `UCrowdFollowingComponent` (Detour Crowd). Ohne das stauen sich 50 Enten vor dem Tor.

**Tor und Mauern:** `ALADefenseStructure` hat einen `UNavModifierComponent` mit `NavArea_Null`. Wird das Tor zerstört, verschwinden Kollision und Modifier, und das NavMesh öffnet den Weg in den Innenhof. Dafür in den Projekteinstellungen `Runtime Generation = Dynamic Modifiers Only` setzen. Das ist günstig.

**StateTree pro Ente (über Unterbäume oder Parameter je Typ):**
```
Root
├─ FollowLane           → bis Lane-Ende oder bis eine Struktur blockiert
├─ AttackStructure      → Tor oder Mauer (Berserker: Schaden ×4 gegen Strukturen)
├─ PushToVault          → sobald das Tor offen ist
├─ StealGold            → nimmt Gold aus der Kammer (StealAmount je Entenart), 1,5 s Animation
├─ Escape               → läuft mit der Beute die Lane zurück; erreicht sie den Rand, ist das Gold weg
└─ [Ranged] KeepDistance + Throw  → hält 1500–2500 uu Abstand, wirft auf Turm oder Spieler
```

| Typ | HP | Tempo | Besonderheit |
|---|---|---|---|
| Standard | 100 | 350 | – |
| Tank | 500 | 180 | kein Rückstoß, Feuer ist die Antwort |
| Speed | 40 | 750 | nimmt die kürzeste Lane, schwach gegen Blitz |
| Berserker | 220 | 300 | ×4 Schaden gegen Strukturen, stürmt los bei < 600 uu |
| Werfer | 80 | 320 | Fernkampf, greift Bogenschützen und Spieler an |

Diese Werte stehen im `ULADuckTypeData` und werden **nicht** im Blueprint hart hinterlegt. Der `HealthMultiplier` der Welle wird beim Spawnen darauf angewendet.

**Die Schatzkammer ist das Leben des Spielers.** Enten zerstören die Kammer nicht, sie **plündern** sie:
- Die Kammer startet mit z. B. 1000 Gold. Jede Ente, die hineinkommt, nimmt `StealAmount` mit (Standard 25, Tank 80, Speed 15).
- Das Gold wird **sofort** vom Bestand abgezogen. Erreicht der Bestand 0, endet der Run, auch wenn noch Träger unterwegs sind.
- Wird ein **Beuteträger** auf der Flucht getötet, fällt ein `ALAGoldPile`, der nach kurzer Zeit zurück in die Kammer fliegt. Fliehende Enten sind damit Prioritätsziele: Ein Fehler lässt sich noch retten, ein Durchbruch kostet aber trotzdem Spannung.
- Beuteträger sind deutlich markiert (Goldsack, Outline, Pfeil am Bildschirmrand).
- **Goldbonus:** Nach jeder 5. Welle kommt ein kleiner Goldbonus (z. B. +100) in die Kammer, damit lange Runs nicht an einzelnen frühen Fehlern hängen.

**Der Spieler (König)** kann nicht sterben, sondern wird von Werfer-Enten für 5 Sekunden K.o. geschlagen und steht im Bergfried wieder auf. Verloren wird nur über die Schatzkammer. So bleibt der Kern-Loop klar.

## 3.4 Bogenschützen-Türme

- `ALAArcherUnit` ist ein **einfacher Actor mit animiertem SkeletalMesh** und ohne CharacterMovement, denn er steht fest auf dem Turm.
- `ULATargetingComponent` sucht alle 0,2 s per Timer in der `EnemyRegistry` und priorisiert die Ente, die auf ihrer Lane am weitesten vorne ist (dem Schatz am nächsten).
- Die Schützen verschießen **denselben `ALAArrowProjectile`** mit einem eigenen Payload. Ricochet und Elementar-Effekte wirken also automatisch auch für Türme.

## 3.5 Performance-Regeln

- `ULAEnemyRegistry` (WorldSubsystem): Enten melden sich in `BeginPlay` an und bei ihrem Tod ab. **Kein `GetAllActorsOfClass`** im Hot Path.
- Pfeile kommen aus einem **Pool**; 5er-Multishot mit Schnellfeuer erzeugt sonst laufend neue Actors.
- Status-Effekte und Zielsuche laufen über **Timer**, nicht über Tick. Das Tick der Enten wird über den Significance Manager je nach Entfernung gedrosselt.
- Enten: `bEnableUpdateRateOptimizations` am Mesh, Animation Budget Allocator, kein Overlap-Event am Mesh, nur an der Kapsel.
- Ab etwa 200 gleichzeitigen Enten wird CharacterMovement zum Flaschenhals. Dann auf **Mass Entity und Vertex-Animation** umsteigen. Die Architektur oben trennt die Daten so, dass dieser Wechsel später möglich ist.

---

# 4. Konkrete Code-Skizzen

## 4.1 Pfeil mit Ricochet

**Ein wichtiger Fallstrick:** Wenn der Pfeil an einer Ente **blockiert**, ruft `UProjectileMovementComponent` intern `StopSimulating()` auf. Danach lässt sich der Pfeil nicht mehr umlenken. Die Lösung: **Enten überlappen den Pfeil, Welt-Geometrie blockiert ihn.**

Collision-Setup:
- Neuer Object Channel `DD_Projectile`.
- Profil `DD_Arrow`: Block auf WorldStatic und WorldDynamic, Overlap auf Pawn.
- Die Kapsel der Enten steht auf Overlap für `DD_Projectile` und hat `GenerateOverlapEvents` aktiviert.

```cpp
// LADamageTypes.h
UENUM(BlueprintType)
enum class ELAElement : uint8 { None, Fire, Lightning };

USTRUCT(BlueprintType)
struct FLAArrowPayload
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadWrite) float Damage = 25.f;
    UPROPERTY(BlueprintReadWrite) float GravityScale = 0.3f;   // aus der Spannung (siehe 4.3)
    UPROPERTY(BlueprintReadWrite) ELAElement Element = ELAElement::None;
    UPROPERTY(BlueprintReadWrite) float BurnDps = 0.f;
    UPROPERTY(BlueprintReadWrite) float BurnDuration = 0.f;
    UPROPERTY(BlueprintReadWrite) int32 ChainJumps = 0;
    UPROPERTY(BlueprintReadWrite) float ChainDamage = 0.f;
    UPROPERTY(BlueprintReadWrite) float ChainRadius = 700.f;
    UPROPERTY(BlueprintReadWrite) int32 RicochetsLeft = 0;
    UPROPERTY(BlueprintReadWrite) float RicochetRadius = 900.f;
    UPROPERTY(BlueprintReadWrite) float RicochetDamageFalloff = 0.75f;
    TWeakObjectPtr<AController> InstigatorController;
};
```

```cpp
// LAArrowProjectile.h
UCLASS()
class LASTARROW_API ALAArrowProjectile : public AActor
{
    GENERATED_BODY()
public:
    ALAArrowProjectile();

    void Launch(const FVector& Origin, const FVector& Direction, float Speed, const FLAArrowPayload& InPayload);
    void ReturnToPool();

protected:
    UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Collision;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UProjectileMovementComponent> Movement;
    UPROPERTY(EditDefaultsOnly) float RicochetSpeed = 4500.f;
    UPROPERTY(EditDefaultsOnly) float StuckLifetime = 4.f;

    UFUNCTION(BlueprintImplementableEvent) void BP_OnEnemyHit(AActor* Enemy, const FHitResult& Hit);
    UFUNCTION(BlueprintImplementableEvent) void BP_OnRicochet(AActor* From, AActor* To);
    UFUNCTION(BlueprintImplementableEvent) void BP_OnStuck(const FHitResult& Hit);

private:
    UFUNCTION() void HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* Other, UPrimitiveComponent* OtherComp,
                                   int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);
    UFUNCTION() void HandleStop(const FHitResult& Hit);

    AActor* FindRicochetTarget(const AActor* From) const;
    void RedirectTo(AActor* From, AActor* Target);

    FLAArrowPayload Payload;
    TSet<TWeakObjectPtr<AActor>> HitActors;
    bool bInFlight = false;
    FTimerHandle StuckTimer;
};
```

```cpp
// LAArrowProjectile.cpp
ALAArrowProjectile::ALAArrowProjectile()
{
    Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
    Collision->InitSphereRadius(5.f);
    Collision->SetCollisionProfileName(TEXT("DD_Arrow"));
    Collision->SetGenerateOverlapEvents(true);
    RootComponent = Collision;

    Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
    Movement->bRotationFollowsVelocity = true;
    Movement->bShouldBounce = false;
    Movement->bAutoActivate = false;
}

void ALAArrowProjectile::BeginPlay()
{
    Super::BeginPlay();
    Collision->OnComponentBeginOverlap.AddDynamic(this, &ALAArrowProjectile::HandleOverlap);
    Movement->OnProjectileStop.AddDynamic(this, &ALAArrowProjectile::HandleStop);
}

void ALAArrowProjectile::Launch(const FVector& Origin, const FVector& Dir, float Speed, const FLAArrowPayload& InPayload)
{
    Payload = InPayload;
    HitActors.Reset();
    bInFlight = true;
    GetWorldTimerManager().ClearTimer(StuckTimer);

    SetActorLocationAndRotation(Origin, Dir.Rotation());
    SetActorHiddenInGame(false);
    Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

    // Nach StopSimulating() muss die UpdatedComponent neu gesetzt werden (Pool-Wiederverwendung).
    Movement->SetUpdatedComponent(Collision);
    Movement->bIsHomingProjectile = false;
    Movement->HomingTargetComponent = nullptr;
    Movement->ProjectileGravityScale = Payload.GravityScale;   // gespannt = flacher
    Movement->Velocity = Dir * Speed;
    Movement->Activate(true);
}

void ALAArrowProjectile::HandleOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*,
                                       int32, bool, const FHitResult& Sweep)
{
    if (!bInFlight || !Other || HitActors.Contains(Other)) return;

    ILACombatTarget* Target = Cast<ILACombatTarget>(Other);
    if (!Target || !Target->IsAlive()) return;

    HitActors.Add(Other);
    ULACombatLibrary::ApplyArrowHit(this, Other, Payload, Sweep);
    BP_OnEnemyHit(Other, Sweep);

    if (Payload.RicochetsLeft > 0)
    {
        if (AActor* Next = FindRicochetTarget(Other))
        {
            RedirectTo(Other, Next);
            return;
        }
    }
    ReturnToPool();
}

AActor* ALAArrowProjectile::FindRicochetTarget(const AActor* From) const
{
    const ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
    const FVector Origin = From->GetActorLocation();

    FCollisionQueryParams Params(SCENE_QUERY_STAT(ArrowRicochetLOS), false, this);
    Params.AddIgnoredActor(From);
    const FCollisionObjectQueryParams WorldOnly(ECC_WorldStatic);

    AActor* Best = nullptr;
    float BestDistSq = FMath::Square(Payload.RicochetRadius);

    for (ALADuckBase* Duck : Registry->GetAliveDucks())
    {
        if (HitActors.Contains(Duck)) continue;

        const FVector Loc = Duck->GetActorLocation();
        const float DistSq = FVector::DistSquared(Origin, Loc);
        if (DistSq >= BestDistSq) continue;

        // Sichtlinie nur für Kandidaten prüfen, die besser wären → wenige Traces
        if (GetWorld()->LineTraceTestByObjectType(Origin, Loc, WorldOnly, Params)) continue;

        Best = Duck;
        BestDistSq = DistSq;
    }
    return Best;
}

void ALAArrowProjectile::RedirectTo(AActor* From, AActor* Target)
{
    --Payload.RicochetsLeft;
    Payload.Damage *= Payload.RicochetDamageFalloff;

    const FVector Dir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal();
    Movement->Velocity = Dir * RicochetSpeed;
    Movement->ProjectileGravityScale = 0.f;            // Abpraller fliegt gerade …
    Movement->bIsHomingProjectile = true;              // … und lenkt leicht nach, damit er sicher trifft
    Movement->HomingTargetComponent = Target->GetRootComponent();
    Movement->HomingAccelerationMagnitude = 12000.f;

    BP_OnRicochet(From, Target);
}

void ALAArrowProjectile::HandleStop(const FHitResult& Hit)
{
    // Wand, Boden, Mauer: Pfeil bleibt stecken und geht danach zurück in den Pool
    bInFlight = false;
    Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BP_OnStuck(Hit);
    GetWorldTimerManager().SetTimer(StuckTimer, this, &ALAArrowProjectile::ReturnToPool, StuckLifetime);
}

void ALAArrowProjectile::ReturnToPool()
{
    bInFlight = false;
    Movement->StopMovementImmediately();
    Movement->Deactivate();
    Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetActorHiddenInGame(true);
    GetWorld()->GetSubsystem<ULAProjectilePool>()->Release(this);
}
```

## 4.2 Treffer, Feuer-DoT und Kettenblitz

```cpp
void ULACombatLibrary::ApplyArrowHit(AActor* Causer, AActor* TargetActor, const FLAArrowPayload& P, const FHitResult& Hit)
{
    ILACombatTarget* Target = CastChecked<ILACombatTarget>(TargetActor);
    Target->GetHealth()->ApplyDamage(P.Damage, Causer, P.InstigatorController.Get());

    switch (P.Element)
    {
    case ELAElement::Fire:
        Target->GetStatus()->ApplyBurn(P.BurnDps, P.BurnDuration, P.InstigatorController.Get());
        break;
    case ELAElement::Lightning:
        ChainLightning(TargetActor, P);
        break;
    default: break;
    }
}

void ULACombatLibrary::ChainLightning(AActor* FirstTarget, const FLAArrowPayload& P)
{
    UWorld* World = FirstTarget->GetWorld();
    const ULAEnemyRegistry* Registry = World->GetSubsystem<ULAEnemyRegistry>();

    TArray<AActor*, TInlineAllocator<8>> Visited = { FirstTarget };
    AActor* Current = FirstTarget;
    float Damage = P.ChainDamage;

    for (int32 Jump = 0; Jump < P.ChainJumps; ++Jump)
    {
        AActor* Next = Registry->FindNearestAlive(Current->GetActorLocation(), P.ChainRadius, Visited);
        if (!Next) break;

        CastChecked<ILACombatTarget>(Next)->GetHealth()->ApplyDamage(Damage, Current, P.InstigatorController.Get());
        Registry->OnLightningArc.Broadcast(Current, Next); // Niagara-Beam im BP/VFX-Manager
        Visited.Add(Next);
        Current = Next;
        Damage *= 0.8f;
    }
}
```

```cpp
// LAStatusEffectComponent.cpp: ein Timer pro Ente, der nur läuft, solange sie brennt
void ULAStatusEffectComponent::ApplyBurn(float Dps, float Duration, AController* Instigator)
{
    BurnDps = FMath::Max(BurnDps, Dps);                    // stärkeres Feuer gewinnt, kein Stapeln
    BurnRemaining = FMath::Max(BurnRemaining, Duration);   // Dauer wird erneuert
    BurnInstigator = Instigator;

    if (!GetWorld()->GetTimerManager().IsTimerActive(BurnTimer))
    {
        GetWorld()->GetTimerManager().SetTimer(BurnTimer, this, &ULAStatusEffectComponent::TickBurn, BurnInterval, true);
        OnBurnStarted.Broadcast();                         // Feuer-Niagara an
    }
}

void ULAStatusEffectComponent::TickBurn()
{
    BurnRemaining -= BurnInterval;
    Health->ApplyDamage(BurnDps * BurnInterval, GetOwner(), BurnInstigator.Get());
    if (BurnRemaining <= 0.f || !Health->IsAlive())
    {
        GetWorld()->GetTimerManager().ClearTimer(BurnTimer);
        BurnDps = 0.f;
        OnBurnEnded.Broadcast();
    }
}
```

## 4.3 Bogen: Schnellschuss, Spannen und Multishot

```cpp
// Enhanced Input: IA_Fire Started → PressFire, Completed → ReleaseFire
void ULABowComponent::PressFire()
{
    bTriggerHeld = true;
    if (GetWorld()->GetTimeSeconds() >= NextReadyTime) BeginCharge();
    // sonst lädt der Bogen noch nach → OnReady() startet das Spannen, solange die Taste gehalten wird
}

void ULABowComponent::ReleaseFire()
{
    bTriggerHeld = false;
    if (bCharging)
    {
        Fire(GetCharge());
    }
    else if (NextReadyTime - GetWorld()->GetTimeSeconds() <= BufferWindow)
    {
        bBufferedTap = true;   // Tipp kurz vor Ende des Nachladens → Schnellschuss nachholen
    }
}

void ULABowComponent::BeginCharge()
{
    bCharging = true;
    ChargeStartTime = GetWorld()->GetTimeSeconds();
    OnChargeStarted.Broadcast();   // Sehnen-Animation, Knarren, Lauftempo × 0,8
}

float ULABowComponent::GetCharge() const
{
    if (!bCharging) return 0.f;
    const float Linear = FMath::Clamp(float(GetWorld()->GetTimeSeconds() - ChargeStartTime) / Stats.ChargeTime, 0.f, 1.f);
    return 1.f - FMath::Square(1.f - Linear);   // ease-out: die erste Hälfte kommt schnell
}

void ULABowComponent::OnReady()   // ReadyTimer, läuft nach FireInterval ab
{
    if (bBufferedTap)      { bBufferedTap = false; Fire(0.f); }
    else if (bTriggerHeld) { BeginCharge(); }
}

void ULABowComponent::Fire(float Charge)
{
    bCharging = false;

    FVector CamLoc; FRotator CamRot;
    OwnerController->GetPlayerViewPoint(CamLoc, CamRot);
    const FVector Up = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Z);

    // 1. Zielpunkt unter dem Fadenkreuz bestimmen
    FHitResult AimHit;
    const FVector TraceEnd = CamLoc + CamRot.Vector() * 20000.f;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(BowAim), false, GetOwner());
    const FVector AimPoint = GetWorld()->LineTraceSingleByChannel(AimHit, CamLoc, TraceEnd, ECC_Visibility, Params)
                           ? AimHit.ImpactPoint : TraceEnd;

    // 2. Vom Bogen aus auf diesen Punkt schießen → kein Versatz zwischen Fadenkreuz und Pfeil
    const FVector Muzzle = GetMuzzleLocation();
    const FVector AimDir = (AimPoint - Muzzle).GetSafeNormal();

    // 3. Spannung auf Schaden, Tempo und Flugbahn abbilden
    const bool bFull = Charge >= 0.99f;
    FLAArrowPayload Payload = BuildPayload();   // Element, Ricochets usw. aus Stats
    Payload.Damage       = Stats.BaseDamage * FMath::Lerp(1.f, Stats.FullChargeDamageMul, Charge) * (bFull ? 1.2f : 1.f);
    Payload.GravityScale = FMath::Lerp(Stats.MinGravity, Stats.MaxGravity, Charge);
    const float Speed    = FMath::Lerp(Stats.MinSpeed, Stats.MaxSpeed, Charge);
    const float Spread   = Stats.SpreadAngleDeg * (bAiming ? Stats.AdsSpreadScale : 1.f);

    const int32 N = Stats.ArrowCount;
    for (int32 i = 0; i < N; ++i)
    {
        const float Alpha = (N == 1) ? 0.f : (float(i) / (N - 1)) - 0.5f;  // -0.5 … +0.5
        const FVector Dir = AimDir.RotateAngleAxis(Alpha * Spread, Up);

        ALAArrowProjectile* Arrow = GetWorld()->GetSubsystem<ULAProjectilePool>()->Acquire(ArrowClass);
        Arrow->Launch(Muzzle, Dir, Speed, Payload);
    }

    NextReadyTime = GetWorld()->GetTimeSeconds() + Stats.FireInterval;
    GetWorld()->GetTimerManager().SetTimer(ReadyTimer, this, &ULABowComponent::OnReady, Stats.FireInterval);
    OnFired.Broadcast(Charge, bFull);   // Animation, Sound, Kamera-Kick skaliert mit Charge
}
```

## 4.4 Wellen-Manager

```cpp
// LAWaveTypes.h
USTRUCT(BlueprintType)
struct FLASpawnGroup
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName DuckTypeId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Count = 5;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float SpawnInterval = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float StartDelay = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 LaneIndex = -1;  // -1 = zufällig
};

USTRUCT(BlueprintType)
struct FLAWaveDefinition : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 WaveNumber = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float HealthMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 CurrencyReward = 50;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName TauntCategory = TEXT("Early");
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FLASpawnGroup> Groups;
};

struct FLAPendingSpawn { float Time; FName DuckTypeId; int32 LaneIndex; };
```

```cpp
// LAWaveManager.h
UENUM(BlueprintType)
enum class ELAWaveState : uint8 { Idle, Intermission, Spawning, InProgress, WaveComplete, RunOver };

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FLAOnWaveCompleted, int32, WaveNumber, const FText&, Taunt);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLAOnWaveStateChanged, ELAWaveState, NewState);

UCLASS()
class LASTARROW_API ALAWaveManager : public AActor
{
    GENERATED_BODY()
public:
    ALAWaveManager() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bStartWithTickEnabled = false; }

    UFUNCTION(BlueprintCallable) void BeginRun();
    UPROPERTY(BlueprintAssignable) FLAOnWaveCompleted OnWaveCompleted;
    UPROPERTY(BlueprintAssignable) FLAOnWaveStateChanged OnStateChanged;

protected:
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(EditInstanceOnly) TArray<TObjectPtr<ALAEnemyLane>> Lanes;
    UPROPERTY(EditDefaultsOnly) float IntermissionDuration = 12.f;
    UPROPERTY(EditDefaultsOnly) int32 MaxAliveDucks = 80;

private:
    void StartIntermission();
    void StartWave();
    void SpawnDuck(const FLAPendingSpawn& Spawn);
    void HandleDuckDied(ALADuckBase* Duck);
    void CompleteWave();
    void SetState(ELAWaveState NewState);

    ELAWaveState State = ELAWaveState::Idle;
    int32 CurrentWave = 0;
    FLAWaveDefinition ActiveWave;
    TArray<FLAPendingSpawn> Schedule;
    int32 NextSpawnIdx = 0;
    int32 AliveCount = 0;
    float WaveClock = 0.f;
    FTimerHandle IntermissionTimer;
    TSharedPtr<FStreamableHandle> PreloadHandle;
};
```

```cpp
// LAWaveManager.cpp
void ALAWaveManager::BeginRun()
{
    CurrentWave = 0;
    StartIntermission();
}

void ALAWaveManager::StartIntermission()
{
    SetState(ELAWaveState::Intermission);

    const ULAWaveProvider* Provider = GetGameInstance()->GetSubsystem<ULAWaveProvider>();
    Provider->BuildWave(CurrentWave + 1, ActiveWave);   // DataTable, danach Endlos-Skalierung; liefert immer eine Welle

    // Enten-Klassen der nächsten Welle asynchron vorladen
    TArray<FSoftObjectPath> ToLoad;
    for (const FLASpawnGroup& G : ActiveWave.Groups)
        if (const ULADuckTypeData* Type = ULADuckTypeData::Find(G.DuckTypeId))
            ToLoad.AddUnique(Type->DuckClass.ToSoftObjectPath());
    PreloadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(ToLoad);

    GetWorldTimerManager().SetTimer(IntermissionTimer, this, &ALAWaveManager::StartWave, IntermissionDuration);
}

void ALAWaveManager::StartWave()
{
    ++CurrentWave;
    Schedule.Reset();
    for (const FLASpawnGroup& G : ActiveWave.Groups)
        for (int32 i = 0; i < G.Count; ++i)
            Schedule.Add({ G.StartDelay + i * G.SpawnInterval, G.DuckTypeId, G.LaneIndex });

    Schedule.StableSort([](const FLAPendingSpawn& A, const FLAPendingSpawn& B) { return A.Time < B.Time; });

    NextSpawnIdx = 0;
    WaveClock = 0.f;
    SetState(ELAWaveState::Spawning);
}

void ALAWaveManager::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (State != ELAWaveState::Spawning) return;
    if (AliveCount >= MaxAliveDucks) return;     // Drossel: Uhr hält an

    WaveClock += DeltaSeconds;
    while (NextSpawnIdx < Schedule.Num()
        && Schedule[NextSpawnIdx].Time <= WaveClock
        && AliveCount < MaxAliveDucks)
    {
        SpawnDuck(Schedule[NextSpawnIdx++]);
    }

    if (NextSpawnIdx >= Schedule.Num())
    {
        SetState(AliveCount > 0 ? ELAWaveState::InProgress : ELAWaveState::WaveComplete);
        if (State == ELAWaveState::WaveComplete) CompleteWave();
    }
}

void ALAWaveManager::SpawnDuck(const FLAPendingSpawn& S)
{
    const ULADuckTypeData* Type = ULADuckTypeData::Find(S.DuckTypeId);
    UClass* DuckClass = Type ? Type->DuckClass.Get() : nullptr;   // wurde in der Pause vorgeladen
    if (!DuckClass || Lanes.IsEmpty())
    {
        UE_LOG(LogLastArrow, Warning, TEXT("Spawn übersprungen: Typ '%s'"), *S.DuckTypeId.ToString());
        return;
    }

    ALAEnemyLane* Lane = Lanes.IsValidIndex(S.LaneIndex) ? Lanes[S.LaneIndex].Get()
                                                         : Lanes[FMath::RandHelper(Lanes.Num())].Get();
    const FTransform SpawnTM = Lane->GetSpawnTransform();

    ALADuckBase* Duck = GetWorld()->SpawnActorDeferred<ALADuckBase>(
        DuckClass, SpawnTM, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
    Duck->InitFromType(Type, ActiveWave.HealthMultiplier, Lane);
    Duck->FinishSpawning(SpawnTM);
    Duck->OnDuckDied.AddUObject(this, &ALAWaveManager::HandleDuckDied);
    ++AliveCount;
}

void ALAWaveManager::HandleDuckDied(ALADuckBase* Duck)
{
    --AliveCount;
    GetWorld()->GetGameState<ALAGameState>()->AddRunCurrency(Duck->GetBounty());

    if (State == ELAWaveState::InProgress && AliveCount <= 0)
        CompleteWave();
}

void ALAWaveManager::CompleteWave()
{
    SetState(ELAWaveState::WaveComplete);
    GetWorld()->GetGameState<ALAGameState>()->AddRunCurrency(ActiveWave.CurrencyReward);

    const FText Taunt = GetGameInstance()->GetSubsystem<ULATauntSubsystem>()
                            ->PickTaunt(ActiveWave.TauntCategory, CurrentWave);
    OnWaveCompleted.Broadcast(CurrentWave, Taunt);   // UMG: Enten-König-Banner + Voice-Line

    StartIntermission();
}

void ALAWaveManager::SetState(ELAWaveState NewState)
{
    State = NewState;
    SetActorTickEnabled(State == ELAWaveState::Spawning);   // Tick läuft nur während des Spawnens
    OnStateChanged.Broadcast(State);
}
```
Wenn die Schatzkammer leer ist (`ALATreasureVault::OnVaultEmptied` → GameMode), stoppt der GameMode den Wellen-Manager (`RunOver`) und ruft `ULAProgressionSubsystem::CommitRunResult` auf.

## 4.5 Fortschritt: Kauf und Rundenbelohnung

```cpp
// LAUpgradeDefinition.h (Auszug)
USTRUCT(BlueprintType)
struct FLAUpgradeLevel
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Cost = 100;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FLAStatModifier> Modifiers;
};

UCLASS(BlueprintType)
class ULAUpgradeDefinition : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FName UpgradeId;        // "Multishot"
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FText DisplayName;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TArray<FLAUpgradeLevel> Levels; // Num() = Maximalstufe
};
```

```cpp
// LAProgressionSubsystem.cpp
UENUM(BlueprintType)
enum class ELAPurchaseResult : uint8 { Success, UnknownUpgrade, Maxed, InsufficientFunds };

ELAPurchaseResult ULAProgressionSubsystem::TryPurchaseBowUpgrade(FName UpgradeId)
{
    const ULAUpgradeDefinition* Def = FindUpgrade(UpgradeId);
    if (!Def) return ELAPurchaseResult::UnknownUpgrade;

    const int32 Level = Profile.GetBowLevel(UpgradeId);
    if (!Def->Levels.IsValidIndex(Level)) return ELAPurchaseResult::Maxed;

    const int32 Cost = Def->Levels[Level].Cost;
    if (Profile.Feathers < Cost) return ELAPurchaseResult::InsufficientFunds;

    Profile.Feathers -= Cost;
    Profile.BowUpgrades.Add(UpgradeId, Level + 1);
    SaveAsync();
    OnProfileChanged.Broadcast(Profile);
    return ELAPurchaseResult::Success;
}

void ULAProgressionSubsystem::CommitRunResult(int32 WaveReached, int32 RunFeathers)
{
    Profile.Feathers += RunFeathers;
    Profile.BestWave = FMath::Max(Profile.BestWave, WaveReached);
    SaveAsync();
    OnProfileChanged.Broadcast(Profile);
}

void ULAProgressionSubsystem::SaveAsync()
{
    ULASaveGame* Save = NewObject<ULASaveGame>();
    Save->Profile = Profile;
    UGameplayStatics::AsyncSaveGameToSlot(Save, SlotName, 0);
}
```
Das Shop-Widget zeigt Preis und Stufe direkt aus `ULAUpgradeDefinition` und dem Profil an und reagiert auf das `ELAPurchaseResult` (z. B. Button rot aufblinken bei `InsufficientFunds`).

---

# 5. Mehrspieler-Vorbereitung (Koop)

**Ziel:** Mehrspieler kommt nicht sofort, aber der Code soll so gebaut sein, dass Koop später **ohne Umbau** möglich ist. Ein nachträglicher Umbau eines Einzelspieler-Spiels ist teuer, weil fast jede Klasse betroffen ist. Von Anfang an richtig gebaut kostet es etwa 10–15 % mehr Arbeit.

**Modell:** Unreals eingebaute Replikation mit **Listen-Server**. Ein Spieler hostet, bis zu 3 weitere treten bei. Einzelspieler ist einfach ein Listen-Server mit nur einem Spieler. Es gibt **einen Codepfad** für beide Fälle, keinen eigenen Offline-Modus. Ein eigener Server wird nicht gebraucht.

## 5.1 Grundregel: Der Server entscheidet

| Läuft nur auf dem Server | Wird repliziert | Nur lokal (kosmetisch) |
|---|---|---|
| GameMode, WaveManager, Spawning | GameState: Welle, Zustand, Gold der Kammer | Pfeil-Flug auf anderen Clients |
| Enten-KI (AIController existiert nur dort) | Enten: Position (CharacterMovement), HP, Brennt-Flag | Niagara, Sounds, Schadenszahlen |
| Schaden, DoT, Kettenblitz, Ricochet | PlayerState: Bogenwerte, Kills, Run-Federn | Hitmarker, Kamera-Kick, Fadenkreuz |
| Gold stehlen, GoldPile, Goldbonus | Schatzkammer, GoldPile, Tor-HP | HUD |
| Türme und Zielwahl | | |

**Regeln für den Code, ab Schritt 1:**
- Gameplay-Änderungen nur hinter `HasAuthority()`. Clients schicken nur Eingaben per Server-RPC.
- Kein `GetPlayerController(0)` / `GetPlayerCharacter(0)` in der Spiellogik. Der Spieler kommt immer über Owner, Instigator oder Controller.
- Zustand, den die UI braucht, liegt in replizierten Variablen mit `OnRep_`. Die UI hört auf Delegates und funktioniert so auf Host und Client gleich.
- Reine Effekte laufen über `NetMulticast, Unreliable`. Gehen sie verloren, ist das egal.
- `LAHealthComponent` repliziert `Health` mit `OnRep_Health`. Der Tod wird auf dem Server ausgelöst; Clients spielen nur die Animation.
- **Testen von Anfang an** mit *Play → Net Mode: Play As Listen Server, 2 Spieler* im Editor.

## 5.2 Pfeile im Netz

Pfeile werden **nicht als Actors repliziert**. Bei 4 Spielern mit Multishot und Schnellfeuer wären das zu viele Netzwerk-Objekte.

```
Client drückt/lässt los
  ├─ spielt sofort einen kosmetischen Pfeil ab (fühlt sich ohne Verzögerung an)
  └─ Server_Fire(Muzzle, AimDir, Charge)                   Server-RPC, reliable
        Server: prüft (Nachladezeit, Charge ≤ 1, Muzzle nah am Spieler)
        ├─ simuliert die echten Pfeile (Pool, Treffer, Schaden)
        └─ Multicast_FireCosmetic(Muzzle, AimDir, Charge)  unreliable, der Schütze ignoriert es
```

```cpp
void ULABowComponent::Fire(float Charge)       // läuft beim lokal steuernden Spieler
{
    const FLAShot Shot = BuildShot(Charge);     // Muzzle, AimDir, Charge (Trace aus der Kamera wie in 4.3)
    SpawnArrows(Shot, /*bCosmetic*/ !GetOwner()->HasAuthority());
    if (!GetOwner()->HasAuthority()) Server_Fire(Shot);
    else                             Multicast_FireCosmetic(Shot);
}

void ULABowComponent::Server_Fire_Implementation(const FLAShot& Shot)
{
    if (!ValidateShot(Shot)) return;            // Nachladezeit, Charge, Abstand Muzzle → Pawn
    SpawnArrows(Shot, /*bCosmetic*/ false);     // echte Pfeile, machen Schaden
    Multicast_FireCosmetic(Shot);
}

void ULABowComponent::Multicast_FireCosmetic_Implementation(const FLAShot& Shot)
{
    if (GetOwner()->HasAuthority() || IsLocallyControlled()) return;  // Server und Schütze haben schon
    SpawnArrows(Shot, /*bCosmetic*/ true);      // kosmetische Pfeile ohne Kollision mit Enten
}
```
Kosmetische Pfeile kollidieren nur mit der Welt, damit sie stecken bleiben. Den Treffer zeigt der Server über das replizierte HP-Update und einen `Client_ShowHitMarker` an den Schützen.

**Spürbare Verzögerung bei Treffern:** Mit Koop unter Freunden (Ping meist unter 80 ms) ist reine Server-Trefferprüfung gut genug. Falls nötig, kann der Server später das Ziel um den Ping zurückrechnen (Lag Compensation). Die Architektur verhindert das nicht.

## 5.3 Fortschritt mit mehreren Spielern

- **Jeder Spieler behält seinen eigenen lokalen Spielstand.** Es gibt kein gemeinsames Profil.
- Beim Beitreten schickt der Client seine Upgrade-Stufen per `Server_SetLoadout(...)` an den Host. Der Host berechnet daraus `FLABowStats` und legt sie in den `LAPlayerState`. Für Koop mit Freunden reicht dieses Vertrauen; eine Prüfung gegen Maximalstufen verhindert offensichtlichen Unsinn.
- **Turm-Upgrades** gelten pro Run aus dem Spielstand des Hosts, weil es nur eine Burg gibt.
- Am Run-Ende schickt der Server jedem Spieler `Client_RunFinished(Welle, Federn)`. Jeder Client schreibt das in **seinen** Spielstand (`CommitRunResult`).
- Der Shop ist nur im Menü offen, nicht während eines Runs. So muss kein Kauf live synchronisiert werden.

## 5.4 Balancing nach Spielerzahl

- **Entenanzahl:** `Count × (1 + 0,6 × (Spieler − 1))`, **HP** × `(1 + 0,25 × (Spieler − 1))`.
- **Schatzkammer:** Startgold bleibt gleich. Mehr Spieler sollen besser verteidigen, nicht mehr Puffer haben.
- **K.o.-Spieler** können von Mitspielern in 2 s wiederbelebt werden; sonst steht man nach 5 s im Bergfried auf.
- **Pause zwischen Wellen:** Alle Spieler drücken „Bereit“ (oder der Timer läuft ab). So kann niemand die Pause für die anderen abkürzen.
- `MaxAliveDucks` steigt mit der Spielerzahl nur leicht (80 → 110), weil die Netzlast mit jeder Ente wächst.

## 5.5 Netzwerk-Performance

- Enten: `NetUpdateFrequency` 10–20 statt 100, `NetCullDistanceSquared` passend zur Kartengröße. Die Bewegung glättet CharacterMovement auf dem Client.
- **Iris** (neues Replikationssystem in UE 5) aktivieren, sobald Koop konkret wird. Es skaliert bei vielen Actors besser.
- Status-Effekte repliziert nur als Bitflag (`Burning`), nicht als Timer. Kettenblitz-Bögen als ein Multicast pro Kette, nicht pro Sprung.
- Ab etwa 150 Enten gleichzeitig wird das Netz vor der CPU zum Flaschenhals. Dann hilft der Wechsel auf Mass Entity (siehe 3.5), dessen Replikation deutlich günstiger ist.

## 5.6 Verbindung (später)

Ohne eigenes Backend gibt es zwei Wege, die später gewählt werden:
- **Steam** (Online Subsystem Steam): Freunde einladen über das Steam-Overlay, Steam leitet die Verbindung weiter. Passt, wenn das Spiel auf Steam erscheint.
- **Epic Online Services** (kostenlos): Lobbys und Einladungen auch ohne Steam, plattformübergreifend.

Beides sind Dienste der Plattform, kein eigener Server. Bis dahin funktioniert Koop im LAN und im Editor über die direkte IP.

---

# 6. Schritt 3 im Detail: Enten, Lanes und Plündern

Stand 2026-10-07. Dieser Abschnitt ist die verbindliche Vorgabe für Schritt 3 der Umsetzungsreihenfolge. Er konkretisiert 3.3 und ersetzt dort nichts.

**Ziel:** Im Testlevel `Lvl_LATest` steht eine Greybox-Burg (Mauer, Tor, Schatzkammer dahinter). Ein Test-Spawner schickt Enten über 2 Lanes. Sie zerstören das Tor, plündern die Kammer und fliehen mit der Beute. Ein abgeschossener Träger lässt einen GoldPile fallen, der zur Kammer zurückfliegt. Bei 0 Gold endet der Run.

**Im Umfang:** Standard, Tank, Speed, Berserker. **Nicht im Umfang:** Werfer (Fernkampf, K.o. des Königs) kommt mit den Türmen in Schritt 6; Wellen, `DT_Waves` und Sprüche in Schritt 4; Mauersegmente außer dem Tor; echte Meshes und Animationen (Platzhalter aus Grundformen wie beim Dummy, Goldsack = gelbe Kugel).

## 6.1 Klassen

**Daten**
- `ULADuckTypeData` (PrimaryDataAsset): `MaxHealth`, `WalkSpeed`, `StealAmount`, `StructureDamage`, `AttackInterval`, `StructureDamageMultiplier`, `RushDistance` (0 = kein Ansturm), `DuckClass`.
- Assets unter `/Game/LastArrow/Data/Ducks/`:

| Asset | HP | Tempo | StealAmount | StructureDamage | Multiplier | RushDistance |
|---|---|---|---|---|---|---|
| `DA_Duck_Standard` | 100 | 350 | 25 | 10 | 1 | 0 |
| `DA_Duck_Tank` | 500 | 180 | 80 | 6 | 1 | 0 |
| `DA_Duck_Speed` | 40 | 750 | 15 | 5 | 1 | 0 |
| `DA_Duck_Berserker` | 220 | 300 | 25 | 10 | 4 | 600 |

`AttackInterval` ist für alle 1,0 s. Der Tank macht bewusst weniger Strukturschaden als die Standard-Ente: Seine Stärke ist die Ausdauer, nicht das Aufbrechen. Die Werte sind Startwerte fürs Balancing.

**Gegner (`Enemies/`)**
- `ALADuckBase` (ACharacter, `ILACombatTarget`): HealthComponent, Kopfkugel für Kopftreffer, `CarriedGold` (repliziert), `bDying` (repliziert), Zeiger auf Lane und TypeData, `LaneProgress` (Spline-Distanz). `InitDuck(Type, HealthMultiplier, Lane)` nur auf dem Server. BP-Events: `BP_OnStartLooting`, `BP_OnCarryingChanged`, `BP_OnDied`.
- `ALADuckAIController`: `UCrowdFollowingComponent` als PathFollowing, `UStateTreeAIComponent` mit `ST_Duck`, startet den Baum in `OnPossess`.
- `ALAEnemyLane`: `USplineComponent` vom Spawn zur Kammer, gebaut aus `LanePoints` (lokale Punkte mit Edit-Widget, lineare Segmente; so lassen sie sich im Editor und per unreal-mcp einfach setzen). Optional `BlockingStructure` (`ALADefenseStructure`). Berechnet in `BeginPlay` die Spline-Distanz des Tors (`GateDistance`); die Enten greifen `GateStandOff` (150 uu) davor an und gelten im Gedränge schon innerhalb von `GateReachRadius` (400 uu) als „am Tor“. Der Spline-Anfang ist der Fluchtpunkt, der letzte Punkt liegt in der LootZone.
- `ULAEnemyRegistry` (WorldSubsystem): `Register`, `Unregister`, `GetDucks()`, `OnDuckCountChanged`. Keine Doppelten.
- `StateTree/`: Tasks `FLATask_FollowLane`, `FLATask_AttackStructure`, `FLATask_PushToVault`, `FLATask_StealGold`, `FLATask_Escape`; Conditions `FLACondition_HasLooted` (auch mit leerer Beute), `FLACondition_IsInLootZone`, `FLACondition_IsAtLaneEnd`, `FLACondition_IsBlockedByStructure`. Das Asset `/Game/LastArrow/AI/ST_Duck` (Schema „StateTree AI Component“) ist bewusst flach: Unter `Root` stehen die Zustände in der Reihenfolge Escape → StealGold → PushToVault → AttackStructure → FollowLane, jeder mit seiner Condition als Enter Condition (FollowLane ohne). `Root` hat genau eine Transition „On State Completed → Root“, die nach jedem Abschnitt neu auswählt. Der Zustand der Ente (Fortschritt, Beute) liegt in `ALADuckBase`, die Conditions lesen ihn nur. Das Asset entsteht reproduzierbar aus dem Commandlet `LABuildStateTree` im Editor-Modul `LastArrowEditor` (`UnrealEditor-Cmd LastArrow.uproject -run=LABuildStateTree`, Editor geschlossen); es trägt den Baum auch in die `DA_Duck_*` ein. Über unreal-mcp ging es nicht: Die Objekt-Werkzeuge erreichen die Editor-Daten eines StateTree nicht.
- Welcher StateTree läuft, steht in `ULADuckTypeData::StateTree`; `DuckClass` darf direkt `ALADuckBase` sein, solange es keine eigenen Modelle gibt.

**Burg (`Castle/`)**
- `ALADefenseStructure`: Mesh, Kollisionsbox, HealthComponent (`StructureHealth`, Standard 1000). Die Kollisionsbox ist ein **Dynamic Obstacle mit `NavArea_Null`**. Ein separater `UNavModifierComponent` scheidet aus: Er nimmt seine Fläche aus Kollision, die die Navigation beeinflusst, und diese Kollision würde bei „Dynamic Modifiers Only“ statisch ins NavMesh gebacken und bliebe nach dem Einsturz ein Loch. Schaden nur über `DamageStructure(Amount, Attacker)` von Enten. Implementiert **kein** `ILACombatTarget`, damit eigene Pfeile das Tor nicht treffen. Bei 0 HP: `bDestroyed` (repliziert), Kollision aus, Box nicht mehr navigationsrelevant, Mesh unsichtbar.
- `ALAGoldPile`: repliziert (`bReplicateMovement`), entsteht beim Tod eines Trägers, wartet 1 s, fliegt dann zur Kammer und ruft bei Ankunft `AddGold`.

**Test (`Debug/`)**
- `ALATestSpawner`: im Level platziert, Liste aus (TypeData, Lane), `SpawnInterval`, `MaxAlive`. Läuft nur auf dem Server, stoppt bei `RunOver`. Wird in Schritt 4 durch den WaveManager ersetzt.

**Projekt**
- `Build.cs`: zusätzlich `AIModule`, `NavigationSystem`, `StateTreeModule`, `GameplayStateTreeModule`.
- Projekteinstellungen: NavMesh `Runtime Generation = Dynamic`. „Dynamic Modifiers Only“ (wie in 3.3 angedacht) setzt ein vorab gebautes NavMesh voraus; im World-Partition-Testlevel ist keins gebaut, die Enten fanden keinen Pfad. Dynamic baut das NavMesh beim Start und öffnet das Tor weiter korrekt (Kollision aus). Für die Fertigstellung der Burg später neu bewerten.
- Die Enten finden die Kammer über `ALAGameState::GetVault()`.

## 6.2 Ablauf einer Ente

```
Spawn (Spline-Anfang)
 └─ FollowLane ── Tor heil und erreicht ──► AttackStructure
       │◄──────────── Tor zerstört ─────────────┘
       │ Lane-Ende erreicht
       ▼
    PushToVault ── in der LootZone ──► StealGold (1,5 s) ──► Escape ──► Rand: Ente weg, Gold verloren
```

- **FollowLane:** `MoveToLocation` von Spline-Punkt zu Spline-Punkt ab `LaneProgress`. Ist das Tor der Lane heil, endet die Task am Angriffspunkt vor dem Tor (`GateDistance`), sonst am Lane-Ende.
- **AttackStructure:** alle `AttackInterval` Sekunden `DamageStructure(StructureDamage × StructureDamageMultiplier)`. Endet, wenn das Tor fällt; dann wieder FollowLane.
- **PushToVault:** MoveTo in die `LootZone` der Kammer.
- **StealGold:** `BP_OnStartLooting`, 1,5 s warten, dann `Vault->StealGold(StealAmount)` → `CarriedGold`.
- **Escape:** Lane-Punkte rückwärts bis zum Spline-Anfang, dann `Destroy`. Das Gold wurde beim Stehlen schon abgezogen und ist verloren.
- **Berserker-Ansturm:** In FollowLane und PushToVault: bei `RushDistance > 0` und Abstand zum Ziel (Tor oder Kammer) unter `RushDistance` läuft die Ente mit 1,8-fachem Tempo.

**Sonderfälle**
- **Tod:** StateTree stoppen, aus der Registry abmelden, `bDying` setzen (ausblenden, Kollision aus), nach 2 s zerstören. Bei `CarriedGold > 0` spawnt ein GoldPile mit diesem Betrag.
- **Kammer leer beim Plündern:** `StealGold` liefert 0, die Ente flieht ohne Sack.
- **Lane ohne Tor:** FollowLane läuft bis zum Ende durch.
- **MoveTo schlägt fehl:** Die Task schreibt beim ersten Fehlschlag eine Warnung ins Log und versucht dasselbe Ziel alle 0,5 s erneut. Enten weiter hinten im Gedränge warten so einfach, bis vorne Platz ist.

## 6.3 Netzwerk

- Enten werden repliziert, Bewegung über CharacterMovement, `NetUpdateFrequency` 15. AIController und StateTree existieren nur auf dem Server.
- Repliziert: Health (Komponente), `CarriedGold` (OnRep → Goldsack), `bDying` (OnRep → ausblenden, Kollision aus).
- Tor: Health und `bDestroyed` repliziert; OnRep schaltet auch auf Clients Kollision und Mesh ab. Die Navigation zählt nur auf dem Server.
- GoldPile: `bReplicateMovement`; `AddGold` nur auf dem Server.
- Registry: Enten melden sich auf **allen** Maschinen an und ab (Türme nutzen sie später auf dem Server, ein HUD-Marker auf dem Client).
- Spawner, Schaden und Stehlen nur hinter `HasAuthority()`.

## 6.4 Testlevel

In `Lvl_LATest` per unreal-mcp: Greybox-Mauer aus Würfeln mit Tor-Lücke, `ALADefenseStructure` als Tor, die Schatzkammer dahinter (die bestehende wird verschoben), die Dummies bleiben für Schusstests. Lane A führt durchs Tor, Lane B durch eine Mauerlücke ohne Tor (kürzerer Weg für Speed-Enten). Dazu ein `NavMeshBoundsVolume` und der `ALATestSpawner`.

## 6.5 Tests

**Automatisiert** (Unreal Automation, Kategorie `LastArrow.*`, headless über `UnrealEditor-Cmd -nullrhi`):
- Registry: Anmelden/Abmelden, keine Doppelten, `OnDuckCountChanged`.
- Lane: `GateDistance` auf dem Spline, nächster Punkt vorwärts und rückwärts.
- Schatzkammer: `StealGold` begrenzt auf den Bestand, `AddGold`, `OnVaultEmptied`.
- TypeData: `HealthMultiplier` wird beim `InitDuck` angewendet.

Die KI-Abläufe werden manuell getestet.

**Abnahme im PIE** (Listen Server, 2 Spieler):
1. Gemischte Enten laufen beide Lanes und stauen sich am Tor nicht fest.
2. Das Tor fällt, die Enten plündern, das Gold sinkt bei beiden Spielern.
3. Der Client sieht den Goldsack; schießt der Client einen Träger ab, fliegt der GoldPile zurück und das Gold steigt bei beiden.
4. Eine entkommene Ente kostet das Gold dauerhaft.
5. Bei 0 Gold ist der Run vorbei, der Spawner stoppt.
6. 50 Enten gleichzeitig laufen ohne Ruckeln.

---

# 7. Spielgefühl: Bewegung und Bogen

Stand 2026-10-07. Verbindliche Vorgabe für die Arbeit nach Schritt 3. Sie ersetzt in 3.1a die Bewegungswerte, alles andere dort bleibt.

**Anlass (aus dem Test mit einem Spieler):** Die Bewegung fühlt sich nicht wie ein moderner Shooter an (kein schnelles Springen, kein Auto-Hop), und es gibt keinen sichtbaren Bogen. Der Goldwürfel der Schatzkammer blockierte Enten und Pfeile (inzwischen ohne Kollision).

**Ziel:** Ein knackiges, modernes Ego-Shooter-Gefühl und ein sichtbarer, lebendiger Bogen. **Nicht im Umfang:** Fadenkreuz, Treffermarker, Arm-Animationen, Welt- und Enten-Optik, HUD (kommen danach), echtes Quake-Bunny-Hopping mit Air-Strafe (bewusst nicht), Sicht auf den Bogen anderer Spieler (es gibt noch keinen sichtbaren Spielerkörper).

## 7.1 Bewegung: `ULACharacterMovementComponent`

`ALAPlayerCharacter` bekommt eine eigene Bewegungskomponente (`ObjectInitializer.SetDefaultSubobjectClass`). Sie ersetzt das bisherige Setzen von `MaxWalkSpeed` und den RPC `Server_SetMoveState`, der im Koop zu Rückkorrekturen führt.

**Sprint und Spannen mit Vorhersage.** Zwei Flags laufen über die komprimierten Flags der gespeicherten Bewegungen (`FSavedMove_Character`), damit Server und Client dasselbe rechnen: `Sprint` und `Slowed` (Spannen). Der Charakter setzt sie pro Frame aus seinem Zustand (Sprint nur ohne Zielen und ohne Spannen, wie bisher). `GetMaxSpeed()` liefert daraus das Tempo.

**Startwerte** (alle im Editor einstellbar):

| Wert | Startwert |
|---|---|
| Lauftempo | 650 |
| Sprint-Faktor | 1,35 |
| Spann-Faktor | 0,8 |
| Beschleunigung / Bremsen am Boden | 4096 / 4096, Boden-Reibung 8 |
| Luftkontrolle | 0,6 |
| Sprung-Geschwindigkeit / Schwerkraft-Faktor | 560 / 1,6 |

**Auto-Hop.** Solange die Sprungtaste gehalten wird und der Spieler landet, springt er in diesem Moment wieder ab. Beim Landen mit gehaltener Taste greift keine Bodenreibung, das Tempo bleibt erhalten. Das Horizontaltempo wird auf `Sprint-Tempo × 1,15` gedeckelt; so lässt sich nicht beliebig beschleunigen und niemand läuft den Enten davon.

**Komfort.** Kantensprung-Toleranz 0,1 s (nach dem Verlassen einer Kante noch springen) und Sprung-Puffer 0,1 s (kurz vor der Landung gedrückt zählt als gedrückt). Beides läuft in der Bewegungskomponente, damit es vorhergesagt wird.

**Logik als reine Funktionen**, die ohne Spielwelt testbar sind: `ComputeMaxSpeed(Flags)`, `ClampHopSpeed(Velocity)`, Kantensprung- und Puffer-Fenster.

## 7.2 Bogen: Modell, Sehne, Pfeil

**Modell.** Der Editor-Befehl `LABuildBow` (Commandlet im Modul `LastArrowEditor`, gleiches Muster wie `LABuildStateTree`) erzeugt per Geometry Scripting unter `/Game/LastArrow/Art/Bow/`:
- `SM_LABow`: Holzbogen mit gebogenen Armen, Griff, Nocken. Socket `Muzzle` an der Auflage des Pfeils.
- `SM_LABowString`: dünner Zylinder als Sehne (wird zur Laufzeit verschoben und skaliert).
- `SM_LAArrowNocked`: der aufgelegte Pfeil (Schaft, Spitze, Federn), nur sichtbar beim Spannen.
- Materialien `M_LAWood`, `M_LAString`, `M_LALeather` (einfache Farben mit leichtem Glanz, Parameter für die Grundfarbe).

Das Aussehen ist stilisiert und eher low-poly. Wer später ein gekauftes Modell einsetzt, tauscht nur das Mesh in `BP_LAPlayerCharacter` und behält den Socket `Muzzle`.

**Anzeige: `ULABowViewComponent`** (neu, wirkt nur beim lokal gesteuerten Spieler). Die vier Mesh-Teile (`BowMesh`, Sehne oben, Sehne unten, Pfeil) legt der Charakter in seinem Konstruktor an, weil Komponenten im Konstruktor einer anderen Komponente keine Blueprint-Instanzen vertragen (Engine-Meldung „Template Mismatch“); die Anzeige-Komponente findet sie über ihre Namen. Sie aktualisiert pro Frame:
- **Sehne:** Position von der Ruhelage bis zur Kamera-Seite, abhängig von `Bow->GetCharge()`; beim Loslassen schnellt sie in 0,08 s zurück.
- **Pfeil:** sichtbar, solange gespannt wird.
- **Bewegungsablauf (2026-10-07, erweitert):**
  - *Ruhe:* Der Bogen liegt flach (um 85° gerollt) unten in der Bildmitte, leicht nach vorn gekippt, und atmet sanft.
  - *Spannen beginnt:* Er schwingt in etwa 0,2 s nach vorn und oben in die Schussposition (halb aufgerichtet, 40° Roll) und federt am Ende leicht über; dabei legt sich der Pfeil auf. Die Sehne wird erst gezogen, wenn der Bogen oben ist (`GatedPull`).
  - *Gespannt:* Je mehr Spannung, desto stärker zittert der Bogen (Betrag mit der dritten Potenz der Spannung).
  - *Zielen (RMB):* Er rückt weiter zur Bildmitte (18° Roll), ohne Bruch aus der Spannhaltung.
  - *Loslassen:* Rückschlag nach hinten, oben, aufgekippt und verdreht, der in einer Feder ausschwingt. Nach einem Schuss bleibt der Bogen mindestens 0,4 s oben, danach sinkt er weich in die Ruhe.
  - *Sprinten:* seitlich abgesenkt und gekippt, nur solange der Bogen unten ist.
  - Federn und Haltungen sind reine Funktionen in `LABowViewMath.h` (`StepSpring`, `ComputePose`); die Zustände hält `ULABowViewComponent`. Der Charakter meldet das Abschießen über `OnFired` (`NotifyFired`).
  - Skalierung 0,5 (Modell ist 90 Einheiten hoch).
  - *Nachgeschärft nach dem ersten Test:* Die Ruhehaltung liegt bei (44, 0, −17), weil der untere Bildrand bei 90° Sichtfeld in dieser Tiefe nur bis etwa −24 reicht und der Bogen sonst nicht im Bild war (Test `IdleLiesFlatBelowCenter`). Wuchtiger: Hebe-Feder mit weniger Dämpfung (Überschwingen bis etwa 25 %), zusätzlicher Schwung aus der Hebe-Geschwindigkeit (Bogen kippt und verdreht sich), Rückschlag mit 18 Einheiten, 22° Kippen und 28° Verdrehen, doppeltes Zittern bei voller Spannung.
- **Fadenkreuz (`ALAHUD`):** Punkt und vier Striche in der Bildmitte. Beim Spannen zieht es sich von 14 auf 4 Pixel zusammen, beim Zielen etwas enger, bei voller Spannung wird es gold. Die Form liegt als reine Funktion in `UI/LACrosshairMath.h` (getestet), `ALAGameMode` setzt `HUDClass`. Goldanzeige und Treffermarker folgen im Schritt „Welt und HUD“.
- Alles als Parameter am Component, kein Tick auf Servern ohne Spieler (`SetComponentTickEnabled` nur lokal).

Der Mesh-Verweis `BowMesh` am Charakter verschwindet, der Muzzle kommt aus `ULABowViewComponent`; `ULABowComponent::SetMuzzle` bleibt unverändert.

## 7.3 Tests und Abnahme

**Automatisiert** (`LastArrow.Movement.*`, `LastArrow.BowView.*`): Tempo je Flag-Kombination, Deckel beim Hüpfen, Kantensprung- und Puffer-Fenster, Sehnenposition bei Spannung 0 / 0,5 / 1, Pfeil nur beim Spannen sichtbar.

**Abnahme im PIE** (Listen Server, 2 Spieler):
1. Laufen, Sprinten und Springen fühlen sich straff an, kein Rückspringen beim Client.
2. Leertaste halten = fortlaufendes Hüpfen ohne Tempoverlust; das Tempo wächst nicht über den Deckel.
3. Der Bogen ist sichtbar; Spannen zieht die Sehne zurück, ein Pfeil liegt auf, Loslassen schnellt sie zurück.
4. Zielen rückt den Bogen in die Mitte; Sprinten senkt ihn.
5. Pfeile starten weiter am Muzzle; Treffer funktionieren wie vorher.

---

## 7.4 Treffer-Rückmeldung und Schussgefühl

Stand 2026-10-07. Alle Formen liegen als reine Funktionen in `UI/LAHitFeedbackMath.h` (getestet), die Anzeige in `ALAHUD`, `ALAPlayerCharacter`, `ALADuckBase` und `ALAArrowProjectile`.

- **Treffermarker:** vier diagonale Striche um das Fadenkreuz, 0,25 s sichtbar und ausblendend. Weiß bei normalem Treffer, gelb und größer (×1,25) bei Kopftreffer, rot und noch größer (×1,5) bei Abschuss; Abschuss schlägt Kopftreffer.
- **Schadenszahlen:** an der Trefferposition, steigen 0,9 s lang bis 70 Pixel und blenden ab 60 % der Zeit aus; Farbe und Größe wie der Marker. `FLAHitInfo` trägt dafür `HitLocation` (vom Pfeil gesetzt, über `Client_HitConfirmed` zum Schützen).
- **Pfeil-Optik:** der fliegende Pfeil nutzt `SM_LAArrowNocked` (Schwanz hinten, Spitze an der Kollision); fehlt das Mesh, bleibt der Platzhalter-Zylinder.
- **Schussgefühl:** beim Abschuss ruckt die Kamera um 1° (Schnellschuss) bis 3,2° (voller Zug) nach oben, das Blickfeld weitet sich um 1,5° bis 5,5°; beides federt zurück (`UCameraComponent::AddAdditiveOffset`, nur beim lokalen Spieler).
- **Enten:** Jeder Treffer lässt die Ente 0,14 s lang aufpoppen (breiter und gestaucht, Stärke nach Schaden); beim Tod schrumpft sie 0,3 s lang weg, statt sofort zu verschwinden. Beides läuft auf Server und Clients über die replizierten Lebenspunkte; der Actor-Tick ist nur dann an.
- **Bewusst nicht dabei:** Sound (keine Audio-Dateien im Projekt) und eine Pfeilspur (braucht einen Partikel-Effekt, kommt mit der Welt-Optik).

---

## 7.5 Goldanzeige (HUD)

Oben in der Mitte: Münze, Balken und Zahl „Rest / Startgold“ (mit dunklem Schatten, damit sie auf Gelb lesbar ist). Die Formen liegen als reine Funktionen in `UI/LAGoldBarMath.h` (getestet): Balkenfarbe gold, unter 30 % orange, unter 10 % rot und pulsierend; Zahl zählt dem echten Wert hinterher (`SmoothCount`); bei Verlust wackelt die Anzeige und blitzt rot, bei zurückgeholter Beute blitzt sie grün. Die Daten kommen aus der replizierten Schatzkammer (`OnGoldChanged`), funktionieren also auch bei Mitspielern.

## 7.6 Enten: Modell, Aussehen und Animation

- **Modell:** Der Editor-Befehl `LABuildDucks` erzeugt die Ente als fünf Teile unter `/Game/LastArrow/Art/Ducks/`: `SM_LADuckTorso` (Rumpf und Schwanz), `SM_LADuckHead` (Hals, Kopf, Schnabel, Augen), `SM_LADuckWing`, `SM_LADuckLeg` (Flügel und Bein links, rechts gespiegelt) plus Materialien (`M_LADuckBody` mit Farbparameter `Color`, Schnabel, Augen) und `M_LAGold` für den Beutesack. Jedes Teil hat seinen Ursprung im Gelenk (Hals (10,0,90), Schultern (−4,±30,76), Hüften (2,±13,34)).
- **Arten:** `ULADuckTypeData` trägt `BodyTint` und `BodyScale` (Standard gelb ×1, Tank braun ×1,35, Speed hellgelb ×0,8, Berserker rot ×1,1). Beides wird über `ALADuckBase` repliziert, damit auch Mitspieler die Art erkennen.
- **Trefferzonen folgen der Größe:** Kapsel (46 × 80) und Kopf-Trefferzone (Mitte (16, 0, 56), Radius 22, relativ zur Kapselmitte) werden mit `BodyScale` skaliert; der Kopf sitzt dadurch immer 136 Einheiten (im Modellmaß) über den Füßen. Getestet in `HitboxFollowsSize`.
- **Laufanimation:** `LADuckAnim::Walk` (reine Funktion): Kippen, Wippen, gegengleicher Beinschritt, Flügelzucken und Kopfnicken im Schritt-Takt, Ausschlag mit dem Tempo.
- **Angriffsanimation am Tor:** `LADuckAnim::Attack` als Schleife über ein `AttackInterval`: Erholen, langsames Ausholen (zurücklehnen, Kopf hoch, Flügel spreizen), schneller Stoß (Körper schiebt nach vorn, Kopf pickt nach unten), kurzes Halten. Der Treffer (`DamageStructure`) landet am Ende der Schleife. `FLATask_AttackStructure` schaltet mit `SetAttacking(true/false)` die Schleife an und aus; `bAttacking` und `AttackPeriod` werden repliziert.
- **Plünderanimation:** `LADuckAnim::Loot`: über die Truhe gebeugt, gesenkter Kopf, 3 schnelle Pick-Hiebe pro Sekunde, Flügel schlagen mit. `FLATask_StealGold` schaltet sie mit `SetLooting(true/false)` an und aus (repliziert als `bLooting`); Vorrang haben Angriff vor Plündern vor Laufen.
- **Enten blockieren sich nicht:** Die Kapsel reagiert auf den Pawn-Kanal mit Overlap statt Block. So werden Enten mit Beute nicht von neu hereinkommenden aufgehalten; Mauern und Boden blockieren weiter, Pfeile überlappen weiter. Die Detour-Crowd verteilt sie trotzdem.
- Animiert wird nur, was sichtbar ist (`WasRecentlyRendered`) und solange die Ente lebt.

## 7.7 Burg, Tor, Schatztruhe

Der Editor-Befehl `LABuildCastle` erzeugt unter `/Game/LastArrow/Art/Castle/`: `SM_LACastle` (Mauern mit Zinnen, vier Ecktürme und zwei Tor-Türme mit roten Kegeldächern, Bergfried mit Zinnenkranz und Fahne, Hofboden; die Dreiecke dienen als Kollision), `SM_LAGate` (Holztor mit Eisenbändern, im Maß der Kollisionsbox 100 × 600 × 500) und `SM_LAVault` (Truhe mit Goldhaufen), dazu Materialien (`M_LAStone`, `M_LAStoneDark`, `M_LARoof`, `M_LAFlag`, `M_LAGateWood`, `M_LAGateWoodDark`, `M_LAIron`, `M_LAGrass`, `M_LAPath`). `ALADefenseStructure` und `ALATreasureVault` laden Tor- bzw. Truhen-Modell beim Start; fehlen sie, bleiben die Platzhalter-Würfel. Im Testlevel ersetzt der Actor `Castle_Walls` die grauen Würfel.

- **Zwei begehbare Türme** (400 × 400 × 400 mit Zinnenkranz und Fahne) stehen links und rechts an den Seitenmauern bei (−9600, ±1760); an jeden führt eine Treppe (16 Stufen à 25 Höhe und 50 Tiefe, Breite 180, direkt an der Seitenmauer von x = −8600 bis zur Plattform bei x = −9400). Die Stufen liegen unter der Schrittgrenze von 45, man kommt also jederzeit wieder hinauf. Der Spieler startet auf dem linken Turm (`PlayerStart` bei (−9600, −1760, 470)).
- **Beide Mauerlücken sind geschlossen:** `Gate` (600 breit) vor Lane A und `Gate_B` (400 breit, Actor-Skalierung Y 0,667) vor Lane B; beide sind `ALADefenseStructure`. Lane B hat damit ebenfalls ein Tor als `BlockingStructure` (Spec 6.4: Lane B hatte zuerst keins).

## 7.8 Licht, Himmel, Gelände (Testlevel)

Tief stehende, warme Sonne (Pitch −17°, Intensität 9, Farbe 255/190/120) mit langen Schatten, leichter warmer Nebel (Dichte 0,004), Rasen (`M_LAGrass`) auf dem erweiterten Boden und zwei Erdwege entlang der Lanes (`M_LAPath`); der Spielplatz der Vorlage (54 Actors) ist entfernt.

---

# Umsetzungsreihenfolge

1. **C++-Modul anlegen:** im Editor *Tools → New C++ Class*. Dazu den Collision-Channel `DD_Projectile` und die Profile. Ab hier jede Klasse nach den Regeln aus 5.1 bauen und mit 2 Spielern im Editor testen.
2. **Kampfgrundlage:** `LAHealthComponent`, `LACombatTarget`, `LATreasureVault` mit Goldbestand, Pfeil mit Pool. Spielbar mit einer Dummy-Ente.
3. **`LAEnemyRegistry`, Lanes, `LADuckBase`** mit StateTree (FollowLane → AttackStructure → StealGold → Escape), `LAGoldPile`, dazu Tor-NavModifier. Details in Abschnitt 6.
4. **`LAWaveManager`** mit `DT_Waves` und den Sprüchen aus `DT_Taunts`.
5. **`LABowStats` und Upgrade-Definitionen**, danach Ricochet, Feuer und Blitz.
6. **Türme und Bogenschützen.**
7. **Fortschritt:** `LAProgressionSubsystem`, `LASaveGame` und Shop-UI.
8. **Später, Koop:** Loadout-Übertragung, Wiederbeleben, Bereit-Schalter, Skalierung nach Spielerzahl, Iris, dann Steam oder EOS für Einladungen.

### 7.11 Außenwelt, Gelände und Wege (Stand 2026-10-08)
- `LATerrain::Height` = Hügel + Burgrücken (hinter der Burg) + `Rolling` (sanfte Wellen, 0–140) − Flussbett. Flach bleiben: Platz vor der Burg (x < −7200), Spawn (x > −400), Fluss samt Brückenenden (±800 um `RiverX`) und ein Streifen von 250 um alle Wege (`RoadDistance`).
- Wege: `LALayout` (Hauptweg + drei S-förmige Abzweige); Level-Skript und Layout müssen übereinstimmen.
- Brücke: 1400 lang, Enden senken sich auf Bodenhöhe, Wege enden an ihren Enden.
- Wald (`ALAScenery`): Instanzen sind transient, daher setzt `BeginPlay` sie im Spiel (PIE) neu.
- Torschaden: 4 Stufen (voll bis zerbrochen), beim Zerstören bricht das Tor zusammen; Spieler-Kapsel nutzt Kanal `DD_Player`, den Tore nicht blockieren.
- Spielerstart auf dem linken Turm bei z = 530 (Turmoberkante 400 + Kapsel).

### 7.12 Koboldburg, Fluss, Wege (Stand 2026-10-08, nach 7.11)
- **Gegner = Kobolde** (Anführer: der böse Koboldkönig). Klassen/Assets heißen intern weiter `LADuck*`/`DA_Duck_*`; gebaut wird ein Kobold (grüne Haut, spitze Ohren, Hauer, gelbe Augen, Lendenschurz). Looks: Standard grün, Tank dunkel ×1.35, Speed hellgrün ×0.8, Berserker rotorange ×1.1. Der Koboldkönig selbst ist noch nicht modelliert (Thronturm steht).
- **Koboldburg** (`SM_LAEnemyFort`, Actor `EnemyFort` im Ursprung, Weltkoordinaten): Mauerring x 2800–4700, y ±1450, Tor nach Westen, vier Ecktürme, Thronturm bei x = 4000, zwei Hütten. Spawner liegt im Hof (3000, 0, 50). Das Tal reicht bis x = 4800 (`ValleyMaxX`).
- **Wege**: `LALayout::Lane(Side)` = Hauptweg + Abzweig, mit Catmull-Rom geglättet (Sub = 4); Lanes, Wegmesh (`AppendStrip`, ein Gitterband mit Knoten auf der Kurve) und Gelände (`RoadDistance`, 450 flach) nutzen dieselben Punkte. Das Level-Skript rechnet dieselbe Kurve nach (`build_level_b.py`).
- **Fluss**: Mitte `RiverCenterX(Y)` = RiverX + 600·(cos(0.0005·Y) − 1), an der Brücke (Y = 0) gerade. Quelle am Nordgebirge (Y ≈ 12000, läuft spitz zu), Bett folgt dem Hang (`RiverBedZ`), im Süden weitet sich die Böschung (300 → 2000) zu einer Schlucht, die zwischen den Bergen aus der Karte führt. Wasser = Band `SM_LARiver` (Oberfläche Bett + 16, keine Kollision).
- **Gelände**: `Rolling` (0–140) rollt zwischen den Wegen; flach bleiben Burgvorplatz, Fluss/Brückenenden (±800), Wegstreifen und der Vorplatz der Koboldburg (x > 1600). Bäume meiden Fluss, Steilhänge, Burgen und Spielfeld.
- Brücke 1400 lang, Enden gehen ohne Stufe in die Wege über. Spielerstart z = 530 auf dem linken Turm.

### 7.13 Pfeilflug, Schutz der Koboldburg, Trampelpfad (Stand 2026-10-08)
- **Pfeile** (`LABowStats`): Geschwindigkeit 3000 (Schnellschuss) bis 6500 (voll gespannt), Schwerkraftfaktor 1.0 bis 0.6. Voll gespannt fällt der Pfeil auf 60 m (6000) etwa 2,5 m, auf 90 m etwa 5,6 m (`LABallistics::FlatDrop`). Harte Reichweite `LABallistics::MaxRange` = 9000 (Abstand zum Abschuss, geprüft alle 0,05 s im Pfeil); die Koboldburg liegt 11300 von der Vordermauer entfernt.
- **Schutz**: `ILACombatTarget::IsShootable()`; Kobolde innerhalb der Mauern der Koboldburg (`LALayout::InEnemyFort`) sind für Pfeile nicht treffbar, sobald sie das Tor (x < 2800) verlassen, schon.
- **Trampelpfad**: drei Schichten im Mesh `SM_LARoads`: wellige, je Seite verschieden breite Erdspur (`M_LAPath`, Rauschmaterial), zwei Fahrrillen (`M_LAPathRut`), Kiesel am Rand; jede Lane liegt 0,6 höher als die vorige, damit sich der Hauptweg nicht flackernd überlagert. Rauschmaterial `LAAsset::MakeNoiseMaterial` (Weltposition, zwei Farben, Saturate).
- **Kobold-Modell**: breiter Brustkorb mit Buckel, Wanst, Weste, Gürtel, Lendenschurz, großer Kopf mit langen Ohren, Hauern, Brauen, Zipfelmütze; Gelenke und Kopftreffer-Zone unverändert.

### 7.14 Kobold-Look und Schleichgang (Stand 2026-10-08)
- Vorlage: Cartoon-Kobolde mit großem breitem Kopf, Glubschaugen, weit abstehenden hängenden Ohren, dünnen Stockarmen und -beinen, kleinen runden Füßen und steifem rotbraunem Rock; Haut oliv (Standard), dunkler (Tank), gelbgrün (Speed), orangebraun (Berserker). Gelenke und Kopftreffer-Zone unverändert (Kopf ca. bei (16, 0, 132)).
- `LADuckAnim::Walk`: vorgebeugt (BodyPitch −5), Hüpfer je Schritt (BobZ 6.5), Körper kippt ±6, Kopf kippt dagegen (HeadRoll ±9, Ohren schlackern), Arme pendeln gegengleich zu den Beinen (ArmSwing ±38) und schlenkern nach außen, 2.8 Schritte/s.

### 7.15 Layout nach Skizze, Burgen, Licht (Stand 2026-10-08) – Skizze: `Docs/Layout-Skizze.svg`
- **Koboldburg** steht jetzt bei x −400 … 1500 (Tor nach Westen bei x = −400, Spawn im Hof bei x = −100), 8100 von der Vordermauer entfernt (Bogen-Reichweite 9000). Schwarzer Stein, violette Dächer, grünes Leuchten, Schädel am Tor, Thronturm mit Statue des Koboldkönigs, Lagerfeuer, Hütten. Kobolde sind im Mauerring (`LALayout::InEnemyFort`) nicht treffbar.
- **Drei Wege** (`LALayout::Branch`): Mitte = Hauptweg über die Brücke; Süd (Side −1) = Hügelweg um den Ruinenhügel; Nord (Side +1) = Waldpfad am dichten Wald. Die äußeren queren den Fluss an Furten (y = ±1740, Trittsteine `SM_LAFord`), Nav-Sperren zwischen Brücke/Furten (`River_NavBlock_N1/N2/S1/S2`). Kurven: Catmull-Rom Sub = 6.
- **Landmarken** (`SM_LALandmarks`): Ruine auf dem Ruinenhügel (`LATerrain::RuinHill`, 420 hoch bei (−4600, −3500)), Steinkreis (Turm-Platz) bei (−4300, −900), Lagerfeuer-Posten bei (−950, 2150).
- **Wald** (`ALAScenery`): dichter Wald Nord (zwei Kinds mit `bLimitToArea`), Glühwürmchen (700, schweben 60–420 über dem Boden, leuchtend), neue Keep-out-Zonen (Koboldburg, Ruine, Steinkreis).
- **Menschenburg**: Rauschmaterial für Stein, Sockel, Strebepfeiler, Schießscharten, Turmringe und Fensterschlitze, Torrahmen mit Fackeln, Banner außen, Kaserne/Waffenkammer/Brunnen/Fässer/Kisten im Hof. Tore 400 hoch (= Mauerhöhe).
- **Licht**: Sonne tief von Osten (pitch −11, yaw 160, warm), violetter Nebel (Dichte 0.011), Himmelslicht violett getönt.
- Terrain: eben um die Koboldburg (x −900 … 2100) und entlang der Wege; Furt/Brücke in `BuildRoads` über `Excess` (Brücke ±700, Furt ±560 um die Flussmitte).

### 7.16 Bogen-Gefühl (Stand 2026-10-08)
- **Spannungsstufen** (`LABowFeel::StageOf`): 0 Schnell, 1 ab 0.25, 2 ab 0.6, 3 ab 0.99 (voll). Rast-Klick je Stufe (Pitch steigt), heller Ton und Aufleuchten bei voll; vier Kästchen unter dem Fadenkreuz.
- **Köcher**: 24 Pfeile, +2 pro Sekunde, +1 pro Abschuss (`FLABowStats`); repliziert (`ArrowsLeft`), der Server verwaltet den genauen Stand (`QuiverFloat`). `dd.Ammo 0` schaltet ihn ab. Leer = Klick statt Spannen.
- **Pfeilarten** (Tasten 1–4, Q/E, Mausrad): Normal (1 Pfeil), Feuer (2; brennt 12/s für 4 s), Eis (2; Tempo 45 % für 3 s, 80 % Schaden), Spreng (4; 70 Flächenschaden, 3,5 m, Falloff bis 40 %). Wirkung im Pfeil-Payload, Kobold: `ApplyBurn`, `ApplySlow`, Färbung orange/eisblau, repliziertes `StatusFlags`.
- **Zielhilfe** (Taste G: aus / Flugbahn und Marken / zusätzlich Vorhalt): Entfernungsmarken 30/60/90 m, Flugbahn mit Aufschlagpunkt, grüne Vorhalt-Raute (`LABowFeel::ComputeLead`). **Wertetafel** mit Tab.
- **Pfeil-Optik**: Leuchtspur (Kegel, länger/heller je Spannung, Farbe je Pfeilart), Einschlag-Effekte `ALAImpactFx` (Funken, Feuer, Eis, Explosion, Staub), Pfeile stecken im Boden (4 s) und im Kobold (1,4 s) mit Nachwippen und Wegschrumpfen.
- **Treffer-Reaktion** der Kobolde (`LADuckAnim::HitReact`): Rückschlag, Arme rudern, Kopftreffer nicken stark; Tank 0.4, Standard 1, Speed 1.5. Quieken beim Treffer, Todesschrei. Kopftreffer und Abschuss: Blickfeld-Ruck, im Einzelspiel 60 ms Zeitlupe (`dd.HitStop`).
- **Sounds** (`ULASfxSubsystem`, 19 synthetische WAVs aus `Art/Audio/make_sounds.py`, Import `LABuildBowFx`): Spannen, Auflegen, Rasten, Loslassen (leicht/voll), Zischen, Treffer (Fleisch, Kopf, Abschuss, Holz), Pfeil steckt, Quieken, Feuer, Eis, Explosion, Wechsel, leer.
- **Balance** (Test `ArrowsToKillPerType`): Standard 100 LP = 1 Volltreffer-Kopf, 2 volle Körpertreffer, 4 Schnellschüsse; Tank 500 LP 5–8 volle Treffer; Speed 40 LP 1 Kopf-Schnellschuss; Schnellschuss und voller Zug bringen etwa gleich viel Schaden pro Sekunde, der volle Zug aber mehr als das Doppelte pro Pfeil.
- **Kobold-Modell aus der 3MF des Nutzers** (`Art/KoboldImport`, `prepare_kobold.py`, `LABuildKobold`): Rumpf, Kopf, Arm, Bein vereinfacht (2600/4800/500/700 Dreiecke), Gelenke als Sockets am Rumpfmesh (`Head`, `ArmL`, `LegL`, `HeadCenter`, `HeadRadius`). Dreiecksreihenfolge für Unreal (linkshändig) umgedreht.

### 7.17 Gerigger Kobold (Stand 2026-10-08)
- **Pipeline** (`Art/KoboldImport`): `prepare_kobold.py` (3MF → `kobold_full.bin`, Unreal-Achsen, Windung gedreht) → `LASimplifyKobold` (Unreal, Material-IDs bleiben, 9000 Dreiecke → `kobold_simple.bin`) → `make_rig.py` (Skelett, Skin-Gewichte, Keule, `kobold.glb`) → `LAImportKoboldRig` (Interchange-glTF-Import als `/Game/LastArrow/Art/Ducks/kobold/SkeletalMeshes/SK_LAKobold`, Materialien `M_DD*` auf den Slots 0–5). glTF-Achsen: `gltf = (ue.x, ue.z, ue.y) · 0.01`.
- **Skelett** (26 Knochen): root, pelvis, spine, chest, neck, head, ear_L/R, clav/upperarm/lowerarm/hand je Seite, thigh/calf/foot je Seite, skirt_F/B/L/R. Bindepose = T-Pose, alle Knochen ohne Drehung. Gewichte regelbasiert (Rock nach Richtung und Höhe, Arme nach Abstand zur Schulter, Beine nach Höhe, Ohren nach Seitenabstand, Hals-Übergänge weich), höchstens 4 Einflüsse.
- **Animation** (`LAKoboldRig`, reine Funktionen, 5 Tests): Stehen, Schleichgang (Doppelschritt-Phase, Hüpfer, Beckenkippen, Gegendrehung, Ohren und Rock schwingen mit Verzögerung), Rennen (Ansturm), Keulenschlag (Phase wie `LADuckAnim::Attack`: Ausholen über den Kopf, schneller Hieb nach vorn unten, Treffer am Ende der Schleife), Plündern, Treffer-Reaktion additiv (Kopftreffer stärker). `ULAKoboldAnimInstance` wertet die Haltung direkt als Pose aus (kein Animation-Blueprint) und blendet Stehen/Gehen/Angriff/Plündern weich.
- **Im Spiel**: `ALADuckBase::KoboldMesh` hängt am Rumpf-Träger (erbt Größe, Treffer-Pop, Schrumpfen); `UpdateRig` gibt Tempo, Angriff, Plündern und Treffer vor. Fehlt das Skeletal Mesh, laufen die starren Teile weiter.
- **Fix im selben Zug**: Die Nav-Sperren im Fluss sind entfernt; sie lagen auf den schrägen Zugängen zu den Furten, und Kobolde auf Nord- und Südweg blieben stehen.

---

# 8. Roguelite-Pfeilsystem (Stand 2026-10-08, vom Nutzer bestätigt)

**Entscheidungen:** (1) Gold bleibt Leben UND Währung (Schatzkammer). Kills bringen zusätzlich Gold, später Goldminen als Einkommen; der Shop lässt eine Mindestreserve stehen. (2) 3 Pfeil-Slots mit festem Wechsel (1/2/3, Mausrad), neuer Pfeil ersetzt einen Slot. (3) Auswahlkarten und Shop in UMG (Mausklick), HUD im Spiel bleibt Canvas. (4) Server-autoritativ, Client schickt nur den Slot.

**Bausteine**
- `ULAArrowDefinition` (PrimaryDataAsset, `Arrows/`): Name, Seltenheit, Farbe, Shop-Preis, Köcherkosten, Direktschaden-Faktor, Brennen, Verlangsamen, Explosion, Element, eigene Modifikatoren. Ein neuer Pfeil = ein neues Asset.
- `LAStats` (`Arrows/LAStatMath.h`, reine Funktionen, getestet): `ELAStat` (Schaden, Angriffstempo, Krit, Tempo, Anzahl, Reichweite, Durchschlag, Abpraller, Teilen, Explosion, Statusdauer, DoT, Kette …) und `FLAStatModifier {Stat, Op, Wert, RequiredStatus}`. Rechenfolge: (Basis + Σ Add) × (1 + Σ Increase) × Π (1 + More). `RequiredStatus` (Bitmaske `ELATargetStatus`: Brennen, Verlangsamt, Gefroren, Blutend) macht Synergien zu Daten ("mehr Schaden gegen Gefrorene").
- `ULABowComponent::ArrowDefinitions` (Index = Pfeilart/Slot) überschreibt die eingebauten Werte aus `LABowFeel`; `RunModifiers` sind die Upgrades des Runs. Leere Liste = altes Verhalten, daher keine Regression. `FLAArrowPayload::DirectDamageFactor` ersetzt den festen Schalter im Pfeil.

**Umgesetzt (Stand 2026-10-09, 119 Tests grün)**
1. Stat-Kern (`Arrows/LAStatMath.h`), `ULAArrowDefinition`, `ULAUpgradeDefinition`, Hook im Bogen. Statt UObject-Effektklassen sind die Mechaniken Zahlen im Payload (`FLAArrowPayload`), die der Pfeil beim Treffer auswertet: so lassen sie sich pooling- und replikationsfreundlich als reine Daten kombinieren.
2. Mechaniken im Pfeil (`ALAArrowProjectile`): Durchschlag, Abpraller (Registry), Explosion mit Rückstoß/Brandherd, Split (Generationen), Blitzkette mit Betäubung, Magnet, Krit, bedingter Schaden (Status-Bitmaske), Kettenreaktion (Legendär). Status am Kobold (`ALADuckBase`): Brennen, Verlangsamen, Einfrieren, Betäuben, Blutung (Stapel, Übertragung beim Tod). Reine Regeln in `Arrows/LAArrowEffectMath.h`.
3. `ULALoadoutComponent` (Spieler): 3 Pfeil-Slots, Upgrades mit Stufen, Flags, Meta-Modifikatoren, repliziert. Bogen wählt nur belegte Slots. Entwickler-Befehle `GiveArrow <Name>`, `GiveUpgrade <Name>`.
4. `ALARunDirector` (nur Server, Zustand in `ALAGameState`): Plan aus `ULARunPlan` (`DA_Run_Forest`, 13 Schritte: Wellen, Elite, Belohnung, Shop, Boss), Wellenuhr mit `MaxAlive`, wartet auf das NavMesh. Koboldarten (Daten): Standard, Tank, Läufer, Berserker, Schild (Frontschaden ×0,25), Heiler, Bogenkobold (Standabstand), Goldräuber, Sprenger, Elite, Koboldkönig.
5. UI (UMG, im Code gebaut): `ULARunScreenWidget` für Belohnung, Shop, Pfeil ersetzen, Run-Ende; Canvas-HUD für Schritt/Gegner/Countdown/Upgrades/Slots. Seltenheiten mit kontrolliertem Zufall (`LARun::Roll`: keine Dopplungen, Gedächtnis, Pity, Seltenes nimmt mit Fortschritt zu). Gold bleibt Leben und Währung: Shop lässt eine Reserve in der Kammer, Kills und Schritte geben Gold, Upgrade „Goldmine" gibt Gold pro Welle.
6. Meta-Progression: `ULAMetaSubsystem` (GameInstance), Slot „LAMeta", Scherben aus Schritten/Abschüssen/Sieg, 11 dauerhafte Upgrades (Startgold, Krit, Schaden, Kopfgeld, Tempo, 6 Pfeil-Freischaltungen), gekauft im Ende-Bildschirm.
7. Balancing: `DA_Balance` (`ULABalanceData`) mit Seltenheits-Gewichten, Preisaufschlägen, Reserve, Pity, Kill-Gold-, Schritt-Bonus- und Lebenspunkt-Faktor.

**Werkzeuge:** Commandlets `LABuildArrows`, `LABuildRun` (Koboldarten, Upgrades, Pool, Plan, Meta, Balance). Testläufe: Startparameter `-LAQuickRun` (Kobolde sterben sofort, Auswahl automatisch) und `-LAStartStep=N` (mitten im Plan einsteigen).

**Bekannte Grenzen / Nächstes:** Splitter-Pfeile des Servers sind für andere Mitspieler nicht sichtbar (Pfeile werden nicht repliziert); Bogenkobolde beschießen nur das Tor (noch nicht den Spieler); Goldmine ist ein Upgrade, kein Gebäude; Spieler-Leben/Heilung/Beute-Chance sind als Stats vorbereitet, aber noch ohne System.

### 8.1 Herz des Schlosses, Goldbeutel und Goldmine (Stand 2026-10-09)
- **Gold und Leben getrennt:** Die Schatzkammer (`ALATreasureVault`) hat ein **Herz** mit Lebenspunkten (`Heart`/`MaxHeart`, Start 120, repliziert, `DamageHeart`/`HealHeart`/`SetMaxHeart`). Bei 0 endet der Run (`OnHeartDestroyed`). **Gold** ist nur Währung (Beutel): Kobolde stehlen es weiter, Kills, Schritt-Boni und Goldminen füllen es, der Shop gibt es aus; ein leerer Beutel beendet nichts, die Shop-Reserve ist 0.
- **Herzschaden:** Plündert ein Kobold die Kammer, stiehlt er Gold und schlägt aufs Herz (`ULADuckTypeData::HeartDamage`: Standard 10, Elite 25, Koboldkönig 60 …). Der Spieler selbst hat kein Leben und wird nicht beschossen.
- **Shop und Upgrades fürs Herz:** „Herzbalsam" (+40) und „Herzensfeuer" (voll) sind Sofort-Effekte (`ULAUpgradeDefinition::HealHeart`, beliebig oft kaufbar, nur im Angebot, wenn das Herz verletzt ist); „Starkes Herz" erhöht das Maximum (Stat `MaxHealth`, auch Meta-Upgrade „Starkes Herz"); der `RunDirector` gleicht das Maximum laufend an (`SyncHeartAndMines`) und füllt den Zuwachs auf.
- **Goldmine als Gebäude:** `ALAGoldMine` (Grundformen, Stolleneingang, Lore mit Gold, warmes Licht, Funken bei Auszahlung). Das Upgrade „Goldmine" (Flag `GoldMine`, bis 3 Stufen) baut je Stufe eine Mine auf einem Bauplatz im Schlosshof (`MineSites`, relativ zur Schatzkammer: (500,−1300), (300,1400), (−350,−900)). Jede Mine zahlt `MineGold` (5) alle `MineInterval` (6 s) in den Beutel, nur in Vorbereitung und Welle (Werte in `DA_Balance`).
- **Anzeige:** oben Herzleiste mit Herz-Symbol (schlägt schneller bei wenig Leben) und daneben der Goldbeutel (Münze, Zahl, grüner/roter Blitz); in der Truhe schwebt ein pulsierender Herz-Kristall mit Licht (Doppelschlag, wird dunkler und schneller, erlischt bei 0).
- **Testschalter:** `-LAGive=GoldMine,GoldMine,HeartMax` (Upgrades/Pfeile beim Start), `-LACam=x,y,z,yaw,pitch` (Spieler setzen, nicht immer zuverlässig).

### 8.2 Test-Bot und Balancing (Stand 2026-10-09)
- **Test-Bot** (`Debug/LABotComponent`, nur Entwicklung): Startparameter `-LABot` lässt den Spieler selbst zielen (Vorhalt, Kopf- bis Körperhöhe), gespannt oder als Schnellschuss schießen, die Pfeilart nach Lage wählen; der Director wählt Karten und kauft im Shop (`BotDecide`). `-LABotError=Grad` macht den Bot ungenauer (1 = geübt, 3,5 = sehr schwach). `-LATimeScale=N` spielt im Zeitraffer, `-LAStartStep=N` steigt mitten im Plan ein. Messwerte stehen als `BALANCE …` im Log (Schritt, Dauer, Herz, Gold, Abschüsse, Tore); Skripte `.superpowers/botrun2.sh <Name> <Zeitraffer> <Timeout> <Fehler>` und `.superpowers/runtests.sh`.
- **Gefundene und behobene Fehler:** (1) Gleichzeitig spawnende Kobolde am selben Punkt verhakten sich im Detour-Gedränge und blieben am Spawn stehen: Spawns haben jetzt Querversatz (`SpawnDuck`) und mindestens 0,4 s Abstand (`LARun::MinSpawnGap`). (2) Das Upgrade „Doppelpfeil" fächerte wie der Dreifachschuss (12°) und verfehlte immer: Upgrade-Pfeile fliegen jetzt fast gebündelt (2,5°). (3) Arrows/Effekte/Kobold-Meshes beeinflussen das NavMesh nicht mehr (`SetCanEverAffectNavigation(false)`).
- **Werte nach Messungen (`DA_Balance`):** Startgold 400 (vorher 1000; sonst blieb Gold ungenutzt), Herz 150, Tore 2500 Lebenspunkte, Herz +10 nach jedem Kampfschritt, Schildfaktor 0,35, Herzschaden Elite 15 / König 40, weichere Lebenspunkte-Rampe, Wellen 1–3 und 5–6 entschärft.
- **Ergebnis (geübter Bot, 1°):** erreicht Schritt 12 von 13 (Boss), Welle 6 lässt das Herz auf 2/150; ein sehr schwacher Bot (3,5°) scheiterte an Welle 3, deshalb wurden die ersten Wellen noch einmal weicher gemacht (noch nicht neu gemessen).

### 8.3 Kobold-Schaufenster, Todes-Animation, Zubehör (Stand 2026-10-09)
- **Schaufenster** (`Debug/LAShowcase`, nur Entwicklung): `-LAShowcase=<Standard|Tank|Speed|Berserker|Shield|Healer|Archer|Thief|Explosive|Elite|King|All>` stellt den Kobold auf den Platz vor der Menschenburg und zeigt nacheinander Stehen, Schleichen, Rennen, Angriff, Plündern, Treffer (Körper, Kopf), Frost, Feuer und Tod, während die Kamera ihn umkreist; oben steht Art und Phase. `-LAShowcaseOnly=<Idle|Walk|Run|Attack|Loot|HitBody|HitHead|Frost|Fire|Death>` wiederholt nur eine Phase (bei `All` mit jeder Art). Fotos: `.superpowers/shot_game.ps1 -Quick 0 -Extra "-LAShowcase=…"` und `.superpowers/montage.ps1`.
- **Todes-Animation** (`LAKoboldRig::Death`): Der Kobold kippt in 0,55 s nach hinten um, die Arme fliegen auseinander, er federt nach, liegt 1 s und schrumpft erst dann weg (`DeathAge`, `bShrinkStarted`).
- **Zubehör pro Art** (`Enemies/LAKoboldProps`, Daten: `ULADuckTypeData::Props`, repliziert als `PropMask`): Schild, Bogen, Heilerstab, Beutesack, Pulverfass, Gehörnter Helm, Krone, Umhang, Schulterpanzer, Irokesenkamm; aus Grundformen an die Knochen gehängt, folgen der Animation.

### 8.4 Zubehör-Meshes, Hauptmenü und Character Builder (Stand 2026-10-09)
- **Zubehör als modellierte Teile**: 13 Static Meshes `/Game/LastArrow/Art/Props/SM_LAProp_*` (Commandlet `LABuildKoboldProps`, Materialien Holz, Stahl, Gold, Stoff, Leder, Leuchten, Knochen). Jede Platzierung ist ein `FLAPropPlacement` (Teil, Knochen, Ort, Drehung, Größe, Farbe) im Raum des Knochens; ohne Angabe gelten `LAKoboldProps::DefaultPlacements`. Das Skelett kommt ohne eingebackene Keule (`NO_CLUB=1 python make_rig.py`, dann `LAImportKoboldRig`). Replikation als Text (`PropData`).
- **Hauptmenü**: Beim Start wartet der `ALARunDirector`, bis im Menü „Spiel starten“ gedrückt wird (`ALAGameState::IsMenuOpen`, RPC `Server_StartGame`). Ohne Menü starten Läufe mit `-LABot`, `-LAQuickRun`, `-LAStartStep=` und `-LANoMenu`. Das Menü (`UI/LAMenuWidget`, reines Slate) ersetzt solange das Spiel-HUD.
- **Character Builder** (nur Host): Rezepte `FLAKoboldRecipe` (Werte, Fähigkeiten, Körperfarbe, Zubehör mit Platzierung, Animations-Feinabstimmung, Einsatz in Wellen) liegen als JSON in `Saved/LACharacters/<Id>.json` (`ULACharacterLibrary`, GameInstance-Subsystem). `BuildType` baut daraus zur Laufzeit ein `ULADuckTypeData` (Klasse und StateTree aus der Vorlage `DA_Duck_<Vorlage>`). Die Vorschau ist `ALAShowcase` im Builder-Modus: Phase von Hand (Stehen … Tod), Kamera (Drehen, Winkel, Abstand, Höhe), Änderungen am Zubehör, an Farbe und Größe wirken live (`ALADuckBase::ApplyPreviewType`), bei anderer Vorlage entsteht der Kobold neu.
- **Animations-Feinabstimmung**: `ULADuckTypeData::AnimTweaks` (X Schrittweite, Y Armschwung, Z Hüpfen; 1 = unverändert, repliziert) wirkt über `LAKoboldRig::TweakWalk` auf die Gehhaltung gegenüber dem Stehen.
- **Einsatz in Wellen**: Rezepte mit `bUseInRuns` mischt der Director ab `FromStep` mit `PerWave` Kobolden in normale Wellen (nicht Elite/Boss); der Plan-Asset bleibt unverändert, die Gruppen stehen in `WaveGroups`.
- **Entwicklungsschalter**: `-LABuilder[=Id]` öffnet den Builder gleich, `-LABuilderPhase=<Idle|Walk|Run|Attack|Loot|HitBody|HitHead|Frost|Fire|Death>`, `-LABuilderYaw=<Grad>` (hält die Kamera an), `-LABuilderScroll=<px>`, `-LAMenuStart=<s>` drückt nach s Sekunden selbst „Spiel starten“.
- Tests: `LACharacterTests` (Zubehör-Text, Rezept-JSON, Bibliothek speichern/laden/löschen, TweakWalk); 128 grün.

### 8.5 Fußgewichte und Umgebungs-Rundflug (Stand 2026-10-09)
- **Fuß-Fehler behoben**: In `make_rig.py` fielen die äußeren Zehen (|y| > 26) aus der Bein-Bedingung und hingen am Becken, deshalb bewegte sich der Fuß nicht ganz. Jetzt zählen alle Eckpunkte mit z < 22 zum Bein (Diagnose: `DBG=1 NO_CLUB=1 python make_rig.py`, erwartet „Fussvertices ohne Bein-Gewicht: 0“), danach `LAImportKoboldRig`.
- **Umgebungs-Rundflug** (`Debug/LAEnvTour`): `-LAEnvTour="x,y,z,yaw,pitch;…" -LAEnvTourTime=<s>` hält die Kamera an festen Punkten (Spieler versteckt, ohne Schwerkraft, HUD aus, ohne Menü). Ersetzt das unzuverlässige `-LACam` für Fotos.
- Koboldburg: Hofboden aus Holz statt schwarzem Stein, Stein etwas heller, Arme des Königs ruhen auf den Knien (die waagerechten „Arme“ waren die Ohren).

### 8.6 Menschenburg-Umbau (Stand 2026-10-09)
- `LABuildCastleCommandlet`: Mauern 180 dick, Krone auf 400 Höhe als **begehbarer Wehrgang** mit Brüstung und Zinnen nur außen. Über den Toren führt ein Sturz auf Kronenhöhe, der Wehrgang läuft also durch. Die Plattformen der zwei begehbaren Türme (Treppe im Hof) sind eben mit dem Wehrgang; ihre Brüstung ist offen zum Gang (x ± 90) und zur Treppe.
- **Ecktürme** (Radius 280): Plattform auf Wehrgang-Höhe mit Brüstungsring, offen zu den zwei Mauern, in der Mitte ein Turmstübchen mit Kegeldach und Fahne.
- **Mauerwerk** aus echter Geometrie: Schichten unregelmäßiger Quader (Länge, Höhe, Vorsprung zufällig, Fugen versetzt), Steinsorten Stein, warmer Stein, dunkler Stein, Moos (unten häufiger). Hofboden mit Steinplatten und Lücken. Materialplätze 8 (warm) und 9 (Moos) neu; Rauschen der Stein-Materialien feiner.
- Weiter gültig: Tor-Lücken, Torpositionen, Treppen, Spielerstart auf dem linken Turm (z = 400 Oberkante).

### 8.7 Boss-Fix, Nanite, Burg-Übergänge (Stand 2026-10-09)
- **Boss steckte fest**: Kapselradius 46 × BodyScale (Koboldkönig 2,2 → 101) passte nicht durch Wege und Tore. Radius ist jetzt auf 58 gedeckelt (Höhe wächst weiter mit). Bot ab Schritt 12 besiegt den König wieder.
- **VSM-Warnung** („Non-Nanite Marking Job Queue overflow“): `LAAsset::CreateStaticMesh` schaltet Nanite ein; Burg, Koboldburg, Wald und Zubehör sind neu gebaut.
- **Burg**: Mauerwerk endet vor den Türmen (Trim 235) und die Mauerstücke an den begehbaren Türmen enden an deren Wänden, damit sich keine Steine überschneiden und flackern.

### 8.8 Flackern, Fahnen, Spielfeld, Wege, Wellen (Stand 2026-10-09)
- **Flackern der Burg**: Ursache waren gleich hohe, sich überlappende Oberseiten (Brüstungsecken, Turmring, Torrahmen, Wehrgang-Platten, oberer Eisenbalken der Tore auf 407 über dem Wehrgang). Jetzt hat jede Brüstung und jedes Ringstück eine eigene Höhe (Lift), Platten liegen auf 399, Torpfeiler auf 402, der Sturz auf 401, der Torbalken (BuildGate) auf 224 statt 241.
- **Fahnen**: Tuch ist ein Gitter (`SM_LAFlag`, Material `M_LAFlagWave`, Windwelle im Vertex-Shader über `LAAsset::AddFlagWave`), gesetzt von `ALACastleFlags` (Spawn im GameMode). Die Stangen bleiben im Burg-Mesh.
- **Spielfeld**: `LALayout::ClampToPlayArea` (x −10700 … −5600, |y| ≤ 3200); `ALAPlayerCharacter::Tick` hält den Spieler darin (Showcase/EnvTour ausgenommen). Test `Layout.PlayAreaClamps`.
- **Irokese** folgt dem Schädelbogen (Profil aus dem Kobold-Mesh), Mesh liegt im Raum des Kopfknochens, Standard-Platzierung 0.
- **Wege**: Gelände-Gitter 125 statt 400 (Ufer und Weg beschreiben dieselbe Fläche), Weg an der Böschung bis 10 höher, nur die Brücke unterbricht den Weg, Furten laufen unter Wasser weiter, Brückenenden laufen auf 62 % Breite zu.
- **Wellenplan** (18 Schritte): Flankenwellen über `Lane`, höhere Lebenswerte in späteren Wellen, zwei Elite-Schritte. Bot (1° Fehler) scheitert bei Welle 5; Menschen spielen besser als der Bot.
- `r.Shadow.Virtual.AllowScreenMessages=0` blendet die VSM-Warnung aus (Nanite ist an den generierten Meshes zusätzlich aktiv).

### 8.9 Bomber, Bogenschützen, Wellenstart, Händler, Routen, Rerolls (Stand 2026-10-09)
- **Sprengkobold**: `ULADuckTypeData::FuseTime` und `FuseBlastDamage`. Am Tor zündet er eine Lunte (blinkt immer schneller rot, `ALADuckBase::StartFuse`), danach `Detonate`: Schaden `FuseBlastDamage` an Bauwerken im Radius `DeathExplosionRadius`, der Kobold stirbt, kein Kill-Gold. Wird er vorher erschossen, gilt der kleinere `DeathExplosionStructureDamage`. Werte: Lunte 1,2 s, Torschaden 320.
- **Bogenkobold**: schießt echte Pfeile (`ALAEnemyArrow`, Bogenflug, `LaunchVelocity`/`FlightTimeFor`), die das Tor beim Einschlag beschädigen; nie den Spieler. Animation `LAKoboldRig::Shoot` (Heben, Spannen, Lösen am Ende des Intervalls, Intervall 2 s), im Anim-Input `bRanged`.
- **Wellenstart per Taste F**: Vorbereitung hat keinen Countdown mehr (`PhaseEndTime = 0`), `[F] Nächste Welle starten` im HUD. Nur der Test-Bot wartet auf die Zeit.
- **Händler** (`ALAShopBuilding`, Mesh `SM_LAShop`, bei (-9300, -1800), R in Reichweite 520): `ULAShopWidget` (Slate) mit Waren, „Sortiment erneuern“ (Basis 40, +20 je weiteres Erneuern, Reset nach jeder Welle, `DA_Balance`), Verkauf zum halben Preis (Pfeile außer dem letzten, Upgrade-Stufen). Server: `ALARunDirector::ShopBuy/ShopReroll/ShopSell`, RPCs am Spieler. Sortiment und Preisregeln liegen im GameState (`ShopOffers`, `ShopPriceMul`, `GetSellPrice`). Shop-Schritte im Plan entfallen, nach jeder Welle gibt es eine Belohnung.
- **Routenwahl** vor normalen Wellen (`ULARouteWidget`): leicht (Anzahl ×0,8, Leben ×0,85) oder schwer (Anzahl ×1,3, Leben ×1,4, `FLARunStep::HardGroups` zusätzlich). Schwer: Bonusgold ×1,5 und Belohnungskarten mit Tiefen-Aufschlag 0,35 plus mindestens einer seltenen Karte. Ohne Wahl gilt F = leicht. Bot: `-LABotRoute=hard`.
- **Reroll der Belohnung**: pro Karte einmal, kostenlos, `FLAOffer::bRerolled`, `RerollOffer` schließt die aktuellen Karten aus; Symbol `LAIcons::Reroll` wird zur Laufzeit gezeichnet.
- Tests: `LARangedBomberTests`, `LAShopTests`, `LARouteTests` (140 gesamt grün). Bot (1° Fehler, leichte Route) fällt beim Elite-Schritt (Schritt 8 von 21).
- Dev-Schalter: `-LAShopOpen` öffnet das Händlerfenster gleich.

### 8.10 Burg-Details und Schildkuppel (Stand 2026-10-09)
- **Materialien**: `MakeNoiseMaterial` mischt zusätzlich eine feine Körnung (Frequenz ×9) über das grobe Fleckenmuster; neue `MakeBandedMaterial` (Ziegelreihen nach Weltmeter-Höhe) für die Dächer beider Burgen.
- **Menschenburg**: Sockelband an den Mauern, Konsolen unter der Brüstung, Ziegeldächer.
- **Koboldburg**: Mauern, Türme, Torpfeiler, Strebepfeiler und Thronturm aus Einzelsteinen (wie bei der Menschenburg, Sorten schwarz, blaugrau, Moos; Materialplätze 8 und 9).
- **Schildkuppel**: `ALAShieldDome` (Mesh `SM_LAShieldDome`, Material `M_LAShield`: Randleuchten, Leuchtraster, Pulsieren, Parameter `Pulse`) ist eine Halbkugel um die Koboldburg (`LALayout::ShieldCenterX = 550`, `ShieldRadius = 6200`). Das Spielfeld ist jetzt der Raum außerhalb der Kuppel (`ShieldDistance`, `ClampToPlayArea`) plus Rückgrenze x −10700 und Streifen |y| ≤ 3200. Läuft der Spieler dagegen, blitzt die Kuppel auf und das HUD zeigt „Das Schild des Feindes hält dich auf“.
- Hinweis: Die seitliche Grenze (|y| ≤ 3200) ist weiter unsichtbar.
- **Korrektur 8.10**: Die Schildkuppel hat Radius 3000 (`LALayout::ShieldRadius`) und sitzt nur über der Koboldburg; der Spieler kommt bis x ≈ −2450 (Brücke).
- **VSM-Warnung gefunden**: `SM_SkySphere` (Himmelskugel, über 3 Mio. cm groß, kein Nanite, warf Schatten) deckte in jeder Clipmap-Stufe alle Seiten der Schattenkarte ab und füllte die Warteschlange (Größe 2 × Threads je Gruppe, siehe `VirtualShadowMapBuildPerPageDrawCommands.usf`). `ALAGameMode::BeginPlay` schaltet den Schatten bei jedem Nicht-Nanite-Mesh mit Radius > 200000 ab. Diagnose: `-LADumpShadow` (Log `SHADOWDUMP`), Commandlet `LACheckNanite`.

### 8.11 Flackern, Kuppel-Abprall, Wirtschaft, Herz (Stand 2026-10-09)
- **Burg-Flackern**: Jeder Quader der Menschenburg ist je nach Lage und Größe 0,3 bis 1,2 cm größer (`Box` im Castle-Commandlet): überlappende Quader haben nie exakt gleiche Flächen mehr.
- **Kuppel prallt Pfeile ab**: `ALAShieldDome` hat eine unsichtbare Kugel nur für den Objekttyp `DD_Projectile`. `ALAArrowProjectile::HandleStop` erkennt sie, zeigt grüne Funken, lässt die Kuppel aufblitzen und gibt den Pfeil sofort zurück in den Pool. Kobolde, Spieler und Zielstrahlen gehen hindurch.
- **Goldmine** zahlt nur noch während einer Welle (nicht in der Vorbereitung), kein Abwarten für Gold. **Startgold** 120 statt 400 (`DA_Balance`).
- **Herz des Schlosses** ist ein stilisiertes, dickes Kissenherz (`SM_LAHeart`: klassische Herzkurve auf feiner Kugel, Superellipsen-Profil, 130 cm breit, tiefe Einkerbung, weißes Glanzlicht, rotes Licht), pocht im Doppelschlag (Größe und Leuchten), wiegt sich langsam und wird mit sinkendem Leben schneller und dunkler.
- **Werkzeug**: `.superpowers/shot_game.ps1` öffnet das Spielfenster auf dem zweiten Monitor, falls vorhanden (Position und Aufnahmebereich folgen dem Bildschirm).

### 8.12 Schild öffnet sich, Laufarten, Ufersaum (Stand 2026-10-09)
- **Schild öffnet sich** in Elite- und Bosswellen für 25 s (`ALAGameState::IsShieldOpen`, gesetzt von `ALARunDirector`): die Kuppel blendet sich aus (Material-Parameter `Open`), die Pfeil-Kugel wird abgeschaltet, das HUD zeigt „Das Schild ist offen: jetzt schießen!“. Test `Run.ShieldOpensForEliteWave`.
- **Laufarten**: `ULADuckTypeData::AnimTweaks` je Art (Tank stampft 0,75/0,7/1,7, Läufer 1,4/1,35/0,7, Berserker 1,2/1,6/1,3, Dieb schleichend, Schützen ruhig, König schwer), gesetzt im `LABuildRun`-Commandlet.
- **Ufersaum**: zwei weiße Streifen entlang der Wasserlinie (`SM_LARiver`, Material `M_LAFoam`), Lage aus dem Schnitt von Gelände und Wasserfläche. Wirkt dezent.
- **Seltene Karten garantiert**: `LARun::Roll` lässt die Garantie auch gelten, wenn die seltenen Karten kürzlich beim Händler gezeigt wurden (behebt einen gelegentlich fehlschlagenden Test und einen Spielfehler nach schweren Wellen).
- **Prüfung im Spiel (Bot mit 9° Fehler)**: Bogenkobolde schießen (29 Pfeile in einer Welle, Schaden 9, Flugzeit 0,9 s), Sprenger zünden am Tor (Torschaden 320).

### 8.13 Meta-Neuausrichtung, Händler-Marker, HUD, Ambiente, Wetter (Stand 2026-10-09)
- **Meta**: Keine dauerhaften Werte-Boni mehr. Der Katalog enthält nur noch Freischaltungen neuer Pfeile (6, mit Scherben). Neu: Hauptmenü „Freischaltungen und Start-Pfeil“ (`ULAMenuWidget::BuildUnlocks`), Wahl eines freigeschalteten Pfeils, mit dem jeder Run zusätzlich zum Basis-Pfeil startet (`ULAMetaSubsystem::SetStartArrow/GetStartArrow`, gespeichert als `ULAMetaSave::StartArrow`, vergeben in `ALAPlayerCharacter::BeginPlay`). Bestehende Mod-Mechanik (`GatherModifiers`) bleibt für spätere Zwecke, ist aber leer.
- **Händler-Marker**: drehende Goldmünze und Schriftzug „HÄNDLER“ (`UTextRenderComponent`, dreht sich zum Spieler) über dem Stand.
- **HUD**: Titel-Banner zu Beginn jeder Welle (3,6 s, Einblendung und Ausblenden) und ein Balken, der zeigt, wie viel der Welle noch übrig ist (`WaveTotal`).
- **Ambiente** (`ALAAmbience`): 46 Blumeninseln in vier Farben (HISM, Meshes `SM_LAFlower*`), 8 Pilzringe, 12 Vögel mit schlagenden Flügeln; Platzwahl mit `IsFreeSpot` (abseits von Wegen, Fluss, Burgen, Schildkuppel).
- **Wetter** (`ALAWeather`, `ELAWeather`: Klar, Nebel, Regen, Dämmerung): pro Welle im Plan (`FLARunStep::Weather`), im GameState repliziert. Blendet Sonne (Stärke, Farbe, Neigung), Höhennebel und einen Regenvorhang (`SM_LARainCurtain`, Material `M_LARain`) weich über. Wellen mit Wetter geben +15 % Gold, die Routenkarten nennen das Wetter. Plan: Welle 3 Dämmerung, 4 Regen, 5 Nebel, 6 Regen, 7 Dämmerung, Elite 2 Nebel, Welle 8 Regen, Boss Dämmerung. Entwicklung: `-LAWeather=<0..3>`.
- Tests: `LAWorldLifeTests`, 143 gesamt grün.

### 8.14 Asset-Durchgang (Stand 2026-10-09)
- **Berge** (`BuildMountain`): sieben Gipfel (5 bis 7 Seiten, gedreht), je vier Ausläufer an den Flanken, Schneekappe mit zweitem, versetztem Kegel nur auf hohen Gipfeln.
- **Ruine und Steinkreis** (`BuildLandmarks`): Mauern aus Einzelsteinen mit bröckelnder Krone (`RuinWall`), kannelierte Säulen mit Sockel, Wulst und Kapitell, Bogen aus Mauerwerk, mehr Geröll; neun Menhire aus fünf versetzten Blöcken mit Spitze und Moosfuß, drei mit leuchtenden Runen, gestufter Altar. Neue Materialien `M_LARuinMoss`, `M_LARuinDark`; Ruinenstein kontrastreicher.
- **Gelände** (`ALAAmbience::SpawnTuftsAndBushes`): Grasbüschel (`SM_LATuft`, dichter an den Wegrändern), Büsche (`SM_LABush`) und kleine Felsen verstreut; Gras-Material mit mehr Kontrast.

### 8.15 Wächter gegen hängende Kobolde (Stand 2026-10-09)
- `ALADuckBase::UpdateStuckWatchdog`: steht ein Kobold mit Verhalten auf einem Weg 6 s lang (Tempo < 12), ohne anzugreifen, zu plündern, zu zünden, gefroren oder am Tor zu sein, wird er 220 cm weiter auf den Weg (NavMesh) gesetzt und neu losgeschickt; Warnung im Log („hing bei … fest“).
- Dev-Schalter: `-LALog` schreibt die Nachzügler-Liste (Position, Tempo, Zustand) ohne Bot, `-LAAutoStart=<s>` drückt F selbst; `-LANoMenu` überspringt das Menü.

### 8.16 Einstellungen, Pause, Zubehör-Texturen, Plakat-Herz (Stand 2026-10-09)
- **Einstellungen** (`Settings/LASettings`, `UI/LASettingsPanel`): Ton (gesamt, Effekte), Grafik (Fenstermodus, Auflösung, VSync, Bildrate, Qualität gesamt und je Bereich über `UGameUserSettings`), Sicht und Steuerung (Blickfeld 70–110, Bewegungsunschärfe, Maus, Zielen/Sprinten umschalten), Anzeige (Fadenkreuz, Schadenszahlen). Gespeichert in `GameUserSettings.ini`, Abschnitt `LastArrow.Settings`. Erreichbar im Hauptmenü und im Pausenmenü; `-LASettings=<Reiter>` (Menü) und `-LAPause[=<Reiter>]` (Spiel) für Bilder.
- **Pausenmenü** (`UI/LAPauseWidget`): Esc oder P; im Einzelspiel steht die Zeit still. „Zum Hauptmenü“ mit Rückfrage lädt die Karte neu (Client: `disconnect`).
- **Zubehör-Materialien**: `M_LAProp*` wurden bisher nie gespeichert (Teile blieben grau). Jetzt `LAAsset::MakePatternMaterial` mit Muster im Objektraum (Maserung, Körnung, Gewebe, Leder), „Color“ bleibt die einfärbbare Grundfarbe. Neu bauen mit `-run=LABuildKoboldProps`.
- **Hornhelm** übernimmt die im Builder abgestimmten Werte (Skalierung 1.94/1.94/2.2, Z 60.5, X 2.5 etwas weiter hinten, damit er von hinten sitzt).
- **Herz** ist ein flaches Plakat (`BuildHeart`, Dicke 2.5) und dreht sich im Spiel immer zur Kamera des Spielers.
- **Nanite-Markierung**: `-run=LAFixMaterials` setzt bei allen Spiel-Materialien die Nutzungs-Markierungen und speichert sie (80 angepasst); `MakeMaterial` setzt sie jetzt selbst. Start ohne die Warnungen „missing usage flag Nanite“.

### 8.17 Zaun, Musik, Tastenbelegung, feineres Zubehör (Stand 2026-10-09)
- **Spielfeldgrenze** (`ALAAmbience::SpawnBorderFence`, `SM_LAFence`): Holzzaun an beiden Längsseiten bei |y| = PlayMaxAbsY + 50; ohne Kollision (die Grenze hält `ClampToPlayArea`), nicht im Wasser. Im dichten Wald am Rand verdecken Bäume ihn.
- **Musik** (`Core/LAMusic`, `Art/Audio/make_music.py`): drei synthetische Schleifen `SW_LA_Music_Menu/Prep/Wave` (Menü, Pause/Händler/Belohnung, Welle), weiches Überblenden, Regler „Musik“ in den Einstellungen. Neu erzeugen: `python -I make_music.py`, dann `-run=LABuildBowFx` (importiert und schaltet die Schleife ein). Läuft auch im Pausenmenü weiter.
- **Tastenbelegung** (`Settings/LAKeys.h`, Reiter „Tasten“): Springen, Schießen, Zielen, Sprinten (über eine Kopie des Eingabe-Kontexts, das Asset bleibt unverändert) sowie alle festen Tasten (Pfeilarten, Zielhilfe, Wertetafel, Händler, Nächste Welle, Pause). WASD und Esc sind fest. Doppelt belegte Tasten tauschen. Gespeichert als `Key_<Aktion>` in `GameUserSettings.ini`.
- **Zubehör**: Helm mit Nieten, Mittelgrat und Nackenschutz, Umhang mit Falten und Zackensaum, Schulterpanzer mit zweiter Platte und Nieten, Irokese mit hellen Spitzen.
- **Pausenmenü im Mehrspielerspiel**: pausiert nur im Einzelspiel; bei Host/Client bleibt die Welt in Bewegung, „Zum Hauptmenü“ trennt den Client (`disconnect`), der Host lädt die Karte neu. Nicht mit echten Clients getestet.

### 8.18 Fließender Fluss (Stand 2026-10-09)
- `LAAsset::MakeFlowMaterial` ersetzt die blaue Fläche: zwei gestreckte Rauschschichten laufen mit der Zeit nach Süden (Quelle liegt im Norden), helle Strömungsstreifen, flaches Wasser am Ufer, tiefes in der Mitte (Quer-UV des Bandes). Der Schaumsaum ist ein durchbrochenes Spitzenband (Masked), das mitströmt.
- Schaumsaum: Uferlinie fein abgetastet (4 cm) und gleitend gemittelt, damit die Gelände-Dreiecke keine Zacken zeichnen; Band 70 breit, leicht ins Wasser gerückt.
- Fehler gefunden: `Noise->Position` muss mit `Position.Connect(0, …)` verbunden werden; `ConnectMaterialExpressions(…, "Position")` hat die Verbindung nicht gesetzt, das Rauschen lief dann ohne Strömung auf der unveränderten Weltposition. Betroffen waren auch `MakeNoiseMaterial` und `MakePatternMaterial` (Zubehör); beide sind behoben, Zubehör neu gebaut (`-run=LABuildKoboldProps`).
- **Ellbogenkugeln** (`make_rig.py`): kleine Kugel (1,5-facher Armradius) am Ellbogen, je zur Hälfte an Ober- und Unterarm gebunden, verdeckt die Lücke beim Beugen (schwarzes Dreieck beim Axthieb). Neu bauen: `NO_CLUB=1 python -I make_rig.py`, dann `-run=LAImportKoboldRig`.

### 8.19 Koboldburg überarbeitet (Stand 2026-10-09)
- Statt wild gemischter Holz- und Knochenzähne tragen die Mauern jetzt echte Zinnen (schwarz/blaugrau im Wechsel), jede zweite mit einer Knochenspitze; Lücken am Tor und vor den Ecktürmen.
- Gepflasterter Weg (flache Platten, 3–4 cm über dem Hofboden) vom Tor zum Thronturm; Treppe, Holztür und Knochenbogen am Thronturm.
- Fackeln (grünes Licht) und Banner mit Schädel an den Innenseiten der Seitenmauern; Fässer und Kisten bei den Hütten.
- Offen (nächster Schritt, wenn gewünscht): Schädel und Hörner über dem Tor sind sehr groß, die Hütten haben nur eine Tür-Andeutung, der Hof ist sonst leer.
- **Koboldburg, Nachtrag**: Torschädel und Hörner etwa auf zwei Drittel verkleinert; Hütten mit Knochenrahmen-Tür, Leuchtfenstern mit Läden und Schädel auf dem First; Hof mit Waffenständern, Kessel mit grünem Sud, Knochenhaufen und Schädelpfählen entlang des Wegs.
- **Pausenmenü im Mehrspielerspiel geprüft** (`.superpowers/mptest.ps1`, Host ohne Fenster plus Client auf dem zweiten Monitor): Client tritt bei, Pausenmenü erscheint, die Welt läuft weiter (Vögel bewegen sich zwischen zwei Fotos). Bot-Läufe: Fehler 0° besteht Welle 1–2 sicher, Fehler 2,5° scheitert bei Welle 5 (Schritt 10).
- **Waffen mit Details**: Keule, Axt, Speer, Schild, Bogen und Stab haben Griffwicklungen, Nieten, Kerben und Eisen-/Goldbänder (Speer: Quaste, Grat, Widerhaken; Schild: Plankenfugen, Randkerben, Buckeldorn; Bogen: Wicklungen an den Wurfarmen, Goldkappen; Stab: Runen, Anhänger).

### 8.20 Zweites Gebiet: Nebelsumpf (Stand 2026-10-09)
- **Auswahl**: „Spiel starten“ öffnet die Gebietswahl (Wald, Sumpf); `Server_StartGame(Gebiet)` → `ALARunDirector::StartFromMenu(ELAArea)` setzt `ALAGameState::Area` (repliziert) und lädt den Plan `LAArea::PlanPath`. Entwicklung: `-LAArea=<0|1>` erzwingt das Gebiet (Bot, Bilder), `-LAAreas` zeigt die Wahl.
- **Gleiche Karte, andere Welt** (Entscheidung: keine zweite `.umap`, weil die Karte World Partition nutzt und Wege, Tore, Burg und Navigation gleich bleiben): `ALAAreaDressing` tauscht zur Laufzeit Meshes und Materialien nach der Tabelle `LAAreaTheme` (Gelände → Moor mit Schlammflecken und Pfützen, Fluss → trübes Wasser, Kiefer → toter Baum, Eiche → Trauerweide, Blumen → Schilf, Koboldburg → moosiger Stein und Strohdach, Pilze leuchten türkis). `ALAWeather` legt dauerhaft dichten Nebel und fahles grünes Licht darüber (`LAWeatherMath::ApplyArea`).
- **Assets** (`-run=LABuildSwamp`): `M_LASwamp*`, `SM_LATreeDead`, `SM_LATreeWillow`, `SM_LAReed`; `MakeSwampGroundMaterial`, `FFlowLook` (Farben und Tempo des Wassers).
- **Kobolde** (`-run=LABuildRun`): Sumpfkriecher (zäh, langsam), Froschreiter (sehr schnell), Giftspucker (Fernkampf), Moorhexe (heilt), Sumpfhauptmann (Elite) und Moorkönig (Boss). Sie nutzen die vorhandenen Verhaltensbäume, nur Werte, Aussehen und Zubehör sind neu.
- **Plan** `DA_Run_Swamp`: 17 Schritte, 7 Wellen, 2 Elite, Boss; Wetter Nebel, Regen, Dämmerung.
- **Bot** (Fehler 1,5°, Zeitraffer 8) scheitert bei Schritt 8 (Elite), der Sumpf ist also schwerer als der Wald. Tests: `LAAreaTests` (Tabellen, Stimmung, Pläne vollständig), 151 insgesamt.

### 8.21 Haltung der Waffen (Stand 2026-10-09)
- `LAKoboldProps::DefaultPlacements`: Axt, Speer, Schild, Bogen und Stab sitzen jetzt mit Absicht in der Hand. Die Drehung kommt aus gewünschten Achsen im Raum des Handknochens (`Held(X, Y)`). Im Stehen zeigt die Knochen-X-Achse nach vorn, Z nach außen; gemessen mit `-LAPropLog`. Schild: Fläche nach vorn/außen, Griff senkrecht in der Faust; Bogen: Griff in der Faust, Wurfarme oben; Stab: senkrecht an der Seite.
- Bogen am hängenden Arm: `LAKoboldRig::BowHold` dreht das linke Handgelenk beim Gehen so, dass der Bogen senkrecht bleibt; im Schuss blendet die Drehung auf die Grundstellung aus (Pose `Shoot`).
- Schulter im Rig: der Schulterwulst des Rumpfs (|y| bis 24) bleibt am Brustknochen (`smooth(23, 32, ay)`), vorher hing er halb am Oberarm und riss beim Armschwung ein Dreieck auf. Fehlersuche: `DBG_ARMS=1 NO_CLUB=1 python -I make_rig.py` färbt die Armröhren weiß.
- Dev-Schalter: `-LABuilderZoom`, `-LABuilderHeight`, `-LABuilderShift` (Nahaufnahmen im Builder), `-LAPropLog`.

### 8.22 Armröhren, Umhang, Stab, Krone (Stand 2026-10-10)
- **Schwarzes Dreieck, wirkliche Ursache:** Beim Vereinfachen der Vorlage (`LASimplifyKobold`) sind die Armröhren zu 297 langen, dünnen Dreiecken zwischen Schulter (|y| 21) und Hand (|y| 68) zerfallen. Beim Beugen spannten sie ein Dreieck auf. `make_rig.py` wirft diese Dreiecke raus (`Armdreiecke entfernt: 297`) und baut je Arm zwei saubere Röhren (Schulter–Ellbogen, Ellbogen–Hand) mit Ellbogenkugel. Neu bauen: `NO_CLUB=1 python -I make_rig.py`, dann `-run=LAImportKoboldRig`.
- **Umhang:** ein zusammenhängendes, zweiseitiges Tuch (Gitter 16 x 20) statt Streifen: schmal an den Schultern, nach unten breiter, fällt weich nach hinten, quer laufende Falten, welliger Saum, Stehkragen und Goldschließe. `M_LAPropCloth` ist `TwoSided`.
- **Stab (Heiler):** waagerecht nach vorn, Spitze leicht erhoben (nach dem Bild des Spielers).
- **Krone:** sitzt mittig oben auf dem Kopf (Ort 2,5 / 0 / 50, Größe 1,75).

### 8.23 Augen neu, Goldkrone, Papierkrone (Stand 2026-10-10)
- **Augen** (`make_rig.py`): Die Farb-Slots um Augen und Pupillen waren beim Vereinfachen durcheinandergeraten (rote und braune Flecken). Alle Sonderfarben-Dreiecke im Augenbereich (760) fliegen raus; jedes Auge ist neu gebaut: weiße Kugel, auf der Außenseite eine schwarze Scheibe (flacher Zylinder, Dicke 1,6) als Pupille, beide am Kopfknochen. `M_LADuckEyeWhite` ist reinweiß (leuchtet leicht), `M_LAKoboldBlack` tiefschwarz und stumpf (gesetzt in `LAImportKoboldRig`).
- **Goldkrone** (`BuildCrown`): geschlossenes, glänzendes Blech (`Lathe`), fünf weiche Zacken mit Perlen, rot-goldener Wulst, Stein vorn. Materialien `M_LACrownGold`, `M_LACrownRim`.
- **Papierkrone** (`ELAKoboldProp::PaperCrown`, Moorkönig): Pappe (`M_LACardboard`, Wellpappe-Streifen), sechs ungleiche Zacken, eingedellt und schief; ein überlappendes Stück Pappe hinten, nur dort drei Streifen Klebeband (`M_LADuctTape`); vorn „KING“ in Filzstift (`M_LAMarker`) aus Strichen. Hinweis: UE ist linkshändig (+Y = rechts) und Roll dreht Y nach −Z; deshalb sind Strecke und Roll der Schrift negiert.

### 8.24 Krakelschrift und Goldkrone aus einem Guss (Stand 2026-10-10)
- **Papierkrone**: „KING“ besteht aus schmalen Bändern, die der Wölbung der Pappe folgen und knapp (0,16 cm) darauf liegen, statt aus aufgesetzten Quadern. Wackelige Linien (Zittern, Krümmung, schwankende Breite), jeder Buchstabe mit eigener Größe, Neigung und Grundlinie, überstehende Enden und doppelt gezogene Striche. `M_LAMarker` ist zweiseitig.
- **Goldkrone**: ein einziges verschweißtes Mesh. `AppendTorus` wird zu einem Ring mit abgerundetem Blechquerschnitt verformt; unten verdickt er zum Wulst, an fünf Stellen wächst er zur Perle aus. Zwei Materialplätze nach Höhe (Gold, rotgoldener Rand) über die Material-IDs der Dreiecke. Keine Nähte zwischen Wand, Rand und Perlen. (`MakeHeightGradientMaterial` existiert, wird aber nicht benutzt: der Objektraum-Verlauf war im Spiel nicht zuverlässig.)
- **Rücknahme (8.24)**: Die Goldkrone aus einem Guss sah wie ein Goldklumpen aus und ist zurückgenommen. Es gilt wieder die Version mit Blech, Wulst, Perlen und rotem Stein (8.23).

### 8.25 Vögel, Schulterloch, Schildhaltung, kein Regenvorhang (Stand 2026-10-10)
- **Vögel** neu: schlanker Körper mit hellem Bauch, rundem Kopf, Schnabel, Augen und gefächertem Schwanz; Flügel aus einem Arm- und einem Handflügel (Gitter mit Federzacken, `M_LABirdFeather` zweiseitig). Flügelschlag mit Gleitphasen, der Handflügel folgt verzögert. **Spiegelung:** beide Flügel hängen an Schulter-Wurzeln, die rechte Wurzel ist an der Körperachse gespiegelt und beide bekommen exakt dieselbe Drehung, so sind die Flügel immer parallel. Foto-Schalter `-LABirdShot` (hält den ersten Vogel bei -3000/0/520 fest).
- **Loch an der Schulter** (Durchblick): nach dem Entfernen der alten Armröhre blieb die Schulter offen. Jetzt schließt eine Hautkugel (Radius 4,6, am Brustknochen) die Stelle (`CHEST_RANGES` in `make_rig.py`).
- **Schild** hängt flach am Körper an der Seite (Fläche nach außen) und schwingt beim Gehen mit dem Arm; beim Angriff schiebt er sich nach vorn.
- **Regen**: der Regenvorhang ist aus (`Rain = 0`); Regenwellen bleiben dunkel und grau. Test angepasst, 151 Tests.

### 8.26 Wachsende Burg, endloser Run (Etappe 1, Stand 2026-10-11)
- **Idee des Spielers:** Nach jedem besiegten Boss gehört das Fort dir, die Burg wächst um zwei Tore und zwei Wege (3 → 5 → 7), die Kobolde kommen auf mehr Wegen, es gibt mehr Gold. Der Run endet erst, wenn das Herz fällt. Danach folgen Turmplätze und Turm-Upgrades (Etappe 2, noch nicht gebaut).
- **Stufen** (`LALayout`): `MaxStage = 2`, `LaneCountForStage`, `GateY(Seite)` (0, ±1200, ±2900, ±4700), `SideOfLaneIndex` (Wellenplan-Reihenfolge: 0 Mitte, 1 Süd, 2 Nord, 3 Süd außen, 4 Nord außen, 5, 6), `PlayMaxAbsYForStage`. Die äußeren Wege queren den Fluss an eigenen Furten (Seite ±2 bei y 2800, ±3 bei y 3950).
- **Welt breiter:** `ValleyHalfY` 3600 → 6800 (Gelände, Fluss, Hügel); Ruinenhügel nach y −6700 verschoben; Lagerfeuer-Posten der Kobolde nach (−150, 3350); Scenery (Bäume) hält die Wege aller Stufen frei, dichter Wald erst ab y 5900; Navigationsvolumen wird in Stufe 2 auf ±7400 gestreckt.
- **Burg** (`BuildCastle(Mesh, Stufe)`): Tore aus `LALayout::GateY`, zwischen je zwei Toren ein begehbarer Turm mit Treppe, Ecktürme ganz außen; Stufe 0 erzeugt dieselben Mauerstücke wie vorher, Stufe 1 und 2 sind `SM_LACastleS1/S2` (Banner an den Türmen, Zierspitzen an den Ecktürmen). Wege der Stufen: `SM_LARoadsS1/S2` (mit Furtsteinen). Neu bauen: `-run=LABuildCastle`, `-run=LABuildWorld`.
- **Laufzeit:** `ALARunDirector::StartRun(…, bEndless)` arbeitet auf einer Kopie des Plans; ist er zu Ende, hängt `TryAppendChapter` ein Kapitel an (`Run/LAChapterMath.h`: Belohnung zum Auftakt, alle Schritte des Grundplans mit 1,3-fach Leben je Kapitel, 1,45-fach Anzahl, mehr Gold, eigene Gruppen für die neuen Wege) und `ExpandCastle` legt Tore (`ALADefenseStructure`) und Wege (`ALAEnemyLane`) an. `ALAGameState` repliziert `Stage` und `Chapter`; `ALAExpansion` (jeder Rechner) tauscht die Burg und legt die Wege der neuen Stufe aus; der Zaun der Spielfeldgrenze rückt nach außen (`RebuildFence`). HUD: goldenes Banner „Das Fort ist gefallen“.
- **Wege im Hof:** neue Lanes laufen im Hof erst nach hinten (x −9650) und dann an der Rückwand zur Beutezone, damit sie nicht an den Treppen hängen bleiben.
- **Dev:** `-LAStage=<0..2>` startet mit ausgebauter Burg. Bot-Lauf Stufe 2 ab Schritt 4: alle sieben Tore werden erreicht, keine hängenden Kobolde. Tests: `LAChapterTests` (Wegtabelle, Kapitel-Rechnung, Burg wächst nach dem Boss), 154 insgesamt.

## 8.27 Türme (Etappe 2)

- `Towers/LATowerMath.h`: Regeln ohne Engine. Zwei Verbesserungswege (Schnellfeuer, Durchschlag) mit je 3 Stufen; auf Stufe 3 kann der andere Weg höchstens Stufe 2 haben. Bau 100 Gold, Verkauf 60 %.
- `ALATowerSite` (zwei Plätze je Tor, Server legt sie im Run an und beim Ausbau der Burg), `ALATower` (schießt echte Pfeile über den Projektil-Pool, Zielwahl Erster/Stärkster/Nächster).
- Bedienung: Taste T in der Nähe eines Platzes, Fenster `ULATowerWidget`; der Server prüft Abstand und Gold (`Server_TowerAction`).
- Modelle: `-run=LABuildTowers`, danach `-run=LAFixMaterials`. Tests: `LastArrow.Tower.*`.
- Fluss: Wege enden an den Ufern, im Wasser liegen nur Trittsteine (geprüft mit Bildern an den Furten).

### 8.27a Überarbeitung der Türme und Salven

- **Salve statt Fächer** (Bogen und Türme): mehrere Pfeile fliegen kurz hintereinander (Bogen 0,09 s, Turm 0,14 s) mit gleicher Kraft und Richtung. Beim Turm zielt jeder Pfeil neu vor. Kein seitliches Auffächern mehr.
- **Schusslinie:** Ein Turm wählt nur Ziele, zu denen eine freie Linie auf dem Projektilkanal besteht (Mauern, Türme, Gelände versperren sie, Kobolde und die Schildkuppel nicht). Ist das beste Ziel verdeckt, nimmt er das nächstbeste.
- **Alle Türme verbessern:** Aktionen `UpgradeAllRapid` und `UpgradeAllPower` im Turmfenster, eine Stufe für jeden Turm, solange das Gold reicht.
- **Optik nach Stufen:** Sockel breiter und höher, Kopf größer, Fähnchen und Glühkugeln wachsen je Stufe, im Vollausbau Krone aus großem Banner bzw. großen Glühkugeln.
- **Schussanimation:** Der Kopf ruckt beim Schuss zurück und kippt leicht (`Recoil`), auch bei Mitspielern.
- **Entwicklung:** `-LATowerDemo` baut und verbessert Türme von selbst; die Tests heißen `LastArrow.Tower.*`.

### 8.27b Bogenschütze, Fahnen, Händler und Burghof

- **Turmbesatzung:** Bis zur zweiten Verbesserungsstufe steht ein Bogenschütze auf dem Turm (spannt den Bogen vor jedem Schuss, lässt ihn danach locker; Sehne, Zugarm und Pfeil werden je Zugstärke gestellt), ab Schnellfeuer 2 oder insgesamt 3 Stufen eine Ballista. Türme werden nur höher, nicht breiter.
- **Fahnen:** Turmfahnen sind die wehenden Tücher (SM_LAFlag mit Windwelle). `ALACastleFlags::FlagLocations(Stage)` richtet die Fahnen an Ecktürmen und begehbaren Türmen der jeweiligen Burgstufe aus; `Rebuild(Stage)` stellt sie beim Ausbau neu auf.
- **Burghof wächst mit:** Kaserne, Waffenkammer, Fässer und Kisten stehen an den Seitenmauern (`CornerY - 500`), Goldminen auf `LALayout::MineSite(Index, Stage)` und rücken beim Ausbau nach außen. Der Händler steht an der Rückwand der Burg (-10330, -800) und schaut in den Hof.
- **Goldmine:** neues Modell `SM_LAGoldMine` (Felshügel, Stollen mit Holzrahmen und Schild, Schienen, Lore mit Gold, Laterne, Fass, Kiste, Spitzhacke), gebaut von `-run=LABuildTowers`.

### 8.27c Animationen überarbeitet

- **Bogenansicht:** Der Bogen besteht aus Mitte und zwei Wurfarmen, die sich beim Spannen bis 11 Grad nach hinten neigen (die Sehnenenden folgen); nach dem Loslassen schwingt die Sehne nach, der Pfeil gleitet kurz von unten an die Sehne. Es gibt bewusst keine Hände (Ego-Ansicht zeigt nur den Bogen).
- **Kobolde (`LAKoboldRigMath.h`):** Eigene Haltung je Art (`EStyle`: Schildträger, Heiler, Sprenger, Hauptmann, König, aus den Traits des Typs), Anlauf- und Kurvenneigung (`AddGait`), Beute-Haltung, Posen für gefroren und betäubt, sechs Todesarten (`EDeath`: hinten, links, rechts, vorn, brennend, gefroren). Jeder Kobold hat eine eigene Schrittphase und einen eigenen Atemtakt.
- **Tests:** `LastArrow.KoboldRig.*`.
- **Nachtrag 8.27c:** Rückprall am Tor (Körper, Kopf, Keulenarm und Ohren zucken direkt nach dem Treffer), Ohren und Rock folgen der geglätteten Beschleunigung und Kurve, der Bogenschütze auf dem Turm atmet und wiegt sich leicht.
- **Hof bei größerer Burg:** je Stufe mehr Zelte mit Tisch an der Rückwand, davor Übungspuppen, dazwischen Heuballen (BuildCastle, ab Stufe 1).
- **Bot (Entwicklung):** schiesst nur auf Ziele bis 5600 Einheiten, schont den Koecher (unter 4 Pfeilen nur nahe Ziele), baut Tuerme und verbessert alle abwechselnd (`-LABotNoTowers` schaltet das ab) und der Haendler-Einkauf spart Gold fuer freie Turmplaetze.

### 8.27d Laden und Kapitelanstieg

- **Laden:** Erneuern bestückt den gesamten Laden neu (auch gekaufte Plätze). Nach jedem Kauf oder jeder Kartenwahl entfernt `PruneOffers` Angebote, die nicht mehr gelten (Upgrade voll ausgebaut, Pfeil schon im Köcher); neue Würfe schließen Voll-Ausgebautes ohnehin aus (auch ohne Spieler-Controller über den zuletzt kaufenden Spieler). Tests: `LastArrow.Run.ShopDropsMaxedOffers`.
- **Kapitelanstieg (`LAChapterMath.h`):** Leben ×1,45 je Kapitel (exponentiell), Gold ×1,22, Anzahl +60 % je Kapitel, gleichzeitig lebende Kobolde +9 je Kapitel. Mit dem Bot (Zielfehler 3°, Türme) schwankt der Lauf stark: vom Boss des zweiten Kapitels bis über Kapitel 5; Feinabstimmung mit echten Spielern steht aus.

### 8.27e Kobolde überholen, Spielfeldgrenze

- **Überholen:** Die Detour-Crowd-Ausweichung ist aus (`SetCrowdObstacleAvoidance(false)`, `SetCrowdSeparation(false)`); stattdessen hat jeder Kobold eine eigene Spur (`LaneOffset`, bis ±84 cm quer zum Weg, im freien Gelände vor der Burg), so laufen schnelle an langsamen vorbei und keiner hängt im Gedränge.
- **Spielfeldgrenze:** Die Kuppel ist rundherum zu umgehen, sobald das Spielfeld breiter als ihr Radius wird; deshalb darf der Spieler nicht weiter nach Osten als die Kuppelmitte (`LALayout::PlayMaxX`). Fällt er trotzdem unter die Welt (Z unter -300), setzt ihn das Spiel an die letzte sichere Bodenstelle zurück. Test: `LastArrow.Chapter.PlayerCannotWalkAroundTheShield`.

### 8.28 Händler als Turmkommando

- **Händler:** verkauft nur noch Türme. Taste R (oder T) am Stand an der Rückwand der Burg öffnet das **Turmkommando**: die Kamera blendet in die Vogelperspektive über das Burgvorfeld, über jedem Turmplatz liegt eine Schaltfläche (leer: bauen, sonst Art und Stufen). Ein Klick wählt den Platz, das Fenster rechts (`ULATowerWidget`) baut, verbessert, verkauft und stellt das Ziel ein; „Alle Türme" verbessert jeden Turm um eine Stufe. R, T oder Esc schließt; das Kommando schließt sich auch selbst, wenn die Belohnungswahl oder das Ende kommt.
- **Bogenverbesserungen:** gibt es nur noch als Belohnung nach einem Sieg (Karten nach der Welle). Der Laden führt keine Pfeile oder Upgrades mehr (`RollShop` leer, `ShopBuy`/`ShopReroll`/`ShopSell` aus).
- **Eingabe:** Alle Fenster melden sich über `LAUiInput` an und ab (Marken). Maus und Stillstand der Figur bleiben, solange irgendein Fenster offen ist; das behebt den Fehler, dass die Belohnungswahl ohne Maus erschien, wenn gerade ein Händlerfenster offen war.
- **Neue Turmarten:** Kanone (Flächenschaden, hoher Bogen), Frostturm (bremst, friert ein), Münzturm (Gold je Welle); je zwei Verbesserungswege mit eigenen Namen (`LATowerMath.h`).
- **Kobolde:** fallen vorerst nur nach hinten um (die anderen Todesarten sind vorbereitet und abgeschaltet); der Speer wird schräg nach außen getragen, damit er nicht durch den Kopf ragt.
- **Entwicklung:** `-LAShopOpen` öffnet das Turmkommando nach 8 s (mit `-LABot` zu fotografieren); Bildschirmfotos über `-LAShotTimes` enthalten jetzt auch Fenster.
- **Nachtrag 8.28:** Solange ein Fenster offen ist (`LAUiInput::IsAnyOpen`), reagieren Spielfigur und Bogen nicht auf Tasten und Maus (`ALAPlayerCharacter::IsUiBlocking`): kein Laufen, Umsehen, Springen, Sprinten, Spannen oder Zielen, auch kein Schuss durch einen Klick im Fenster. Startkarte des Editors und des Spiels ist jetzt `Lvl_LATest` mit `BP_LAGameMode` (die Unreal-Vorlagenwelt `Lvl_ThirdPerson` wird nicht mehr geladen).
- **Turmfenster:** breiter Streifen oben (Info, zwei Verbesserungswege, Ziel und Verkaufen, "Alle Türme"), die Plätze sind kompakte Markierungen (Buchstabe der Art, Stufen); so überdeckt nichts die Plätze oder die Burg. Die Unreal-Vorlageninhalte (ThirdPerson, Variant_*, LevelPrototyping, Characters) liegen jetzt außerhalb des Projekts in `LastArrow_Vorlage_Backup`.

### 8.29 Animationen aus einer Menschen-Datei

- **Quelle:** `exported-model.glb` (28 Knochen, 21 Animationen). `.superpowers/tools/bake_clips.py` rechnet zwölf davon auf das Kobold-Skelett um und schreibt `Enemies/LAKoboldClips.inl` (30 Bilder/s): Sprint, Schwertangriff, Bogen spannen/halten/loslassen, Tod A, B und C, Zittern, Abwehr, Schildhaltung, Treffer mit Rückstoß. Neu backen: `python bake_clips.py <glb> Art/KoboldImport/kobold_rig.json Source/LastArrow/Enemies/LAKoboldClips.inl`.
- **Verfahren:** Die wahre Bindepose der Quelle steht in den inversen Bindematrizen. Je Knochen wird die Welt-Drehung gegenüber der Bindepose berechnet, um die kürzeste Drehung zwischen den Knochenrichtungen beider Skelette korrigiert (verschiedene Proportionen) und dann relativ zum Elternknochen ausgedrückt. Becken-Verschiebung kommt mit (Faktor 145 cm pro m).
- **Einsatz (`LAKoboldAnimInstance.cpp`):** Ansturm = Sprint; Nahkampf = Schwertangriff (langsames Ausholen, Schlag im letzten Fünftel, der Treffer fällt auf das Intervallende); Bogenschütze = Spannen (bis 0,62), Halten (bis 0,93), Loslassen; Tod = Rückwärtssturz B oder C (auf 1,35 s gerafft); eingefroren = Frost-Pose plus Zittern. Gesteuert werden nur Becken, Wirbelsäule, Hals, Kopf, Schultern, Arme und Beine; Ohren, Rock, Stile, Gangneigung bleiben wie vorher.
- **Entwicklung:** `-LANoClips` zeigt die alten Bewegungen zum Vergleich. Test: `LastArrow.KoboldRig.ClipsFromTheAnimationFile`.

## 8.30 Schwierigkeit, Speicherstand und Sondertürme (2026-10-12)

- **Run speichern/fortsetzen:** `ULARunSave` (Slot "DDRun") speichert Gebiet, Kapitel, Schritt, Gold, Herz, Pfeil-Slots, Upgrades und Türme. Pausenmenü "Run speichern" (`Server_SaveRun`), Hauptmenü "Run fortsetzen" (`Server_ResumeRun`, `ALARunDirector::ResumeRun` springt per `JumpToChapter(Kapitel, Schritt)`; der gespeicherte Schritt beginnt von vorn).
- **Türme skalieren mit dem Spieler:** `ALATower::GetEffectiveStats` und `GatherPlayerModifiers` nehmen Bogen-/Meta-Boni und Pfeil-Upgrades der passenden Art (Frost: Einfrieren/Verlangsamen, Kanone: Explosion); der Schuss läuft über `ULAArrowDefinition::ResolveModifiers`. Münzturm: `GoldFromKills`.
- **Sondertürme:** je vier Modellstufen (`SM_LATowerCannon0..3`, `...CannonBarrel0..3`, `...Frost0..3`, `...Mint0..3`, `...MintCoin0..3`). Nur das Kanonenrohr ruckt zurück, die Münze dreht sich allein. Bogen, Hand und Sehnen des Schützen hängen am Kopf.
- **Händler** (R) ist von überall erreichbar; Pfeile und Upgrades werden dort wieder verkauft ("Bogen verkaufen").
- **Härter:** Turmkosten etwa ×2,4, Turmwerte gesenkt, Startgold 260. Neue Kobolde: Sturmbock (klein, sehr schnell, zäh, Rudel von 4–5 auf einem Weg), Frostzauberer (`TowerFreezeRange` 3600: friert alle 6 s einen Turm für 9 s fast ein, `ALATower::ApplyFrost`), und Trägervögel (`ALACarrierBird`, `FLAWaveGroup::bAirborne`): tragen Kobolde über das Feld und setzen sie vor dem Tor ab.

### 8.31 Waffenhändler, Waffen als Pfeil-Slots, Armbrust (Stand 2026-10-14)

- **Der Händlerstand hinten in der Burg ist der Waffenhändler** (Taste H, nur in `ALAShopBuilding::UseRange`). Das Turmkommando (R) bleibt von überall erreichbar und verkauft nur noch Türme; sein Feld "Bogen verkaufen" ist entfallen. Fenster: `ULAShopWidget` (umgebaut, vorher der Pfeil-Laden), geöffnet über `ALAHUD::ToggleWeaponShop`.
- **Eine Waffe ist ein Pfeil-Slot** (`ULAArrowDefinition`). Neue Felder: `ViewStyle` (Bogen, Armbrust), `FireIntervalFactor`, `ChargeTimeFactor`, `MaxWeaponLevel`, `UpgradeBaseCost`, `UpgradeCostGrowth`, `LevelModifiers` und `LevelText`. Drei Slots: Platz 1 ist der Standardbogen (`DA_Arrow_Basic`, nie verkäuflich), Plätze 2 und 3 gehören gekauften Waffen. Wechsel mit 1 bis 3, Q, E und Mausrad (vorhandene Pfeilart-Tasten).
- **Ausbau:** `ULALoadoutComponent::SlotLevels` (repliziert, `GetLevel/SetLevel`); `GatherModifiers(ForArrow)` addiert `LevelModifiers` mal Stufe nur für die eigene Waffe. Preis der nächsten Stufe: `GetUpgradeCost(Level)`, Verkauf: Hälfte von Kaufpreis plus bezahltem Ausbau (`ALAGameState::GetWeaponSellPrice`).
- **Server:** `ALARunDirector::WeaponBuy/WeaponUpgrade/WeaponSell` (Prüfung: Run läuft, Spieler in Reichweite des Standes), Aufrufe über `Server_WeaponBuy/Upgrade/Sell` am Spieler. Sind alle Plätze voll, wählt der Spieler eine Waffe zum Ersetzen (nur Platz 2 oder 3); der Wert der alten Waffe wird verrechnet.
- **Sortiment:** `ULAWeaponCatalog` (`DA_WeaponCatalog`, gebaut von `-run=LABuildArrows`): Armbrust, Dreifachschuss, Durchschlag, Abprall. Weitere Waffen: neue Pfeil-Definition anlegen und im Katalog eintragen.
- **Armbrust (Tripo-Modell):** Blender-Schnitt in Schaft, zwei Bügel und Sehne (`Art/Armbrust`, 14.000 Dreiecke, drei Texturen), Import mit `-run=LABuildCrossbow`. `ULABowViewComponent::SetCrossbow` tauscht die Anzeige: freischwebend ohne Hände, Sehne und Bügel bewegen sich beim Spannen, der Bolzen rutscht nach hinten, nach dem Schuss rollt die Waffe 1,15 s um die Schussachse. Die Ansicht folgt der gewählten Waffe (`ALAPlayerCharacter::UpdateWeaponView`).
- Hände (`SM_LABowHandL/R`) und das Pfeilverkaufs-Feld des Turmkommandos sind entfernt. Die Hände waren nirgends benutzt.
- Entwicklung: `-LACrossbow`, `-LACrossbowDemo`, `-LACrossbowPull=0..1`, `-LACrossbowSide`, `-LAWeaponGive=<Name>`, `-LAWeaponSelect=<Slot>`, `-LAWeaponBuyTest` (Händler-Ablauf ins Log), `-LAShopOpen -LAWeaponShop` (Fenster für Bilder), `-LACam=` (Spielfigur an den Stand setzen: -9900,-800,120,180,0).

### 8.32 Tripo-Modelle im Spiel (Stand 2026-10-14)

- **Weg:** Tripo-GLB (Ordner Tripo3d) → Blender (Skripte verkleinern, ausrichten, Texturen auf 1024) → `Art/Tripo/<Gruppe>/` (FBX plus `<Gruppe>_base/normal/rough.png`) → `-run=LAImportTripo [-Group=Name]` erzeugt Material `M_<Gruppe>` (Farbe mit Parameter Brightness, Normal, Rauheit/Metall gepackt, zweiseitig) und die Netze unter `/Game/LastArrow/Art/Tripo/<Gruppe>/`. Tripo-Modelle schauen in Blender nach -Y; für Unreal um 90 Grad drehen (Blender-Skript beachtet `rotation_mode`, glTF-Objekte nutzen Quaternionen).
- **Händlerstand** (`Stall`, Variante 1): ersetzt `SM_LAShop` in `ALAShopBuilding` (Kollision als Kasten), Münze und Schriftzug darüber angehoben, Beschriftung `WAFFENHÄNDLER`, Helligkeit 0,7.
- **Goldmine** (`Mine`, Variante 1): ersetzt `SM_LAGoldMine` in `ALAGoldMine` (die Goldstücke der Auszahlung steigen an der Lore auf).
- **Standardbogen** (`Bow`, Variante 2, die ohne Sehne): in Griff und zwei Wurfarme zerlegt (Schnitt bei ±13,5 cm), die Wurfarme biegen sich um ihr Gelenk, die Sehne wird wie bisher erzeugt (`FLABowShape.bCustomTips`, `ULABowViewComponent::ApplyBowLook`). Fehlen die Tripo-Teile, bleibt der selbstgebaute Bogen.
- Entwicklung: `-LABowPull=0..1`, `-LAMineDemo`.

### 8.33 Geschossarten und Sturmgewehr (Stand 2026-10-14)

- **Geschossarten:** `ELAProjectileKind` (Pfeil, Kugel, Kanonenkugel) in `ULAArrowDefinition` und `FLAArrowPayload::ProjectileKind`; `ALAArrowProjectile::ApplyLook` wählt Form und Material. Kugeln und Kanonenkugeln bleiben nicht stecken. Der Kanonenturm schießt jetzt Kanonenkugeln.
- **Sturmgewehr (Scherz):** `DA_Arrow_Rifle`, ShopCost 0 und nicht im Katalog: nur per Konsole `LARifle`. Dauerfeuer (`bAutomatic`), Magazin 30 (`MagazineSize`, ersetzt den Köcher), Nachladen 2,4 s (`ReloadTime`), Streuung, feste Kugelgeschwindigkeit. Anzeige: `ULABowViewComponent::SetRifle` (Rückstoß, Hülsenauswurf als `ALADebris`, beim Nachladen fällt das Magazin heraus, ein neues rutscht hinein, Verschluss), Sounds `GunShot, MagOut, MagIn, Bolt, Shell` aus `Art/Audio/make_gun_sounds.py`.
- Modell: `Tripo3d/assault rifle 3d model (1).glb` (hat 16 Teile, keine Texturen) → `tripo_rifle.py` → `Art/Tripo/Rifle` (Gewehr, Magazin), Import `-run=LAImportTripo -Group=Rifle` und `-Sounds`. Entwicklung: `-LAFireFrom/-LAFireTo`, `-LARifleView`.

### 8.34 Maßstab Haus, Waffenhändler und Truhe
- Häuser: 850 × 625 × 612 cm, Tür ca. 205 cm hoch (Spielfigur 184 cm), Mittelpunkt `CornerY - 660`, Kollisionskasten noch geschlossen (Innenraum mit Trophäen später).
- Waffenhändler: 300 × 218 × 333 cm, Tresen ca. 82 cm, `ShopLocation()` = (-10250, -650, 0).
- Truhe: `ChestBlock` (Kobolde, `ECC_Pawn`, Modell + 40 cm) und `ChestPlayerBlock` (nur `ECC_LA_Player`, 0,95 × Modell). Ursache für die unsichtbare Wand: `LootZone` nutzte `OverlapAllDynamic`, der eigene Spieler-Kanal stand dort auf Block; jetzt explizit Overlap.

### 8.35 Gebietswechsel und Eigenschaften im Endlos-Lauf
- **Gebiete:** `ELAArea` hat jetzt Wald, Sumpf, Frostland und Aschland. Nach jedem besiegten Boss wechselt das Gebiet in dieser Reihenfolge (`LAArea::InChapter`, Start im gewählten Gebiet). Frostland nutzt den Wellenplan des Waldes, Aschland den des Sumpfes. Das Menü bietet weiter nur Wald und Sumpf an (`LAArea::MenuCount`).
- **Umsetzung:** `ALARunDirector::TryAppendChapter` baut das nächste Kapitel aus dem Plan des neuen Gebiets (`AreaPlans`, nur im echten Spiel gefüllt, Tests laufen wie vorher) und setzt das Gebiet im GameState. `ALAAreaDressing` merkt sich beim ersten Mal Mesh und Materialien jedes Bauteils (`Originals`) und tauscht von dort nach den Tabellen in `LAAreaTheme`; das erlaubt den Wechsel in beliebiger Reihenfolge und zurück in den Wald. Nach einem Burgausbau wird die Optik nach 2 s noch einmal aufgelegt. `LAWeatherMath::ApplyArea` gibt jedem Gebiet sein Licht (Frost kühl und blass, Asche rot und dunstig).
- **Materialien:** `-run=LABuildBiomes` baut 32 Materialien (`M_LAFrost*`, `M_LAEmber*`) unter `Art/World`. Bäume und Schilf kommen vom Sumpf (`-run=LABuildSwamp`).
- **Eigenschaften (`LAAffix.h`):** Flink (+35 % Tempo), Gepanzert (Körper ×0,55, Kopf ×0,85, 10 % größer), Zäh (3 % Leben pro Sekunde), Explosiv (beschädigt beim Tod Tore und Mauern im Umkreis 380 cm), Behütet (heilt Kobolde im Umkreis 500 cm). Ab Kapitel 2 trägt ein normaler Kobold mit 18 % (Kapitel 3: 30 %, ab Kapitel 4: 40 %) eine, ab Kapitel 3 mit 25 % zwei. Elite-Kobolde immer (ab Kapitel 3 zwei), Bosse nie. Eigenschaften geben 1,5-faches Gold. Sichtbar durch Färbung und eine Kugel über dem Kopf (`AffixGem`).
- **Härte:** Die Lebenspunkte steigen bis Kapitel 4 um 1,45 je Kapitel, danach nur noch um 1,2 (`LAChapter::HealthFactor`).
- **Entwicklung:** `-LAJumpChapter=N` springt nach 6,5 s in Kapitel N, `-LAAffixDemo` stellt fünf Kobolde mit je einer Eigenschaft und einen ohne vor die Kamera, `-LAQuickRun` überspringt die Vorbereitung.
- **Bauen:** Beide Module bauen jetzt ohne Unity-Bündelung (`bUseUnity = false`), weil mehrere UI- und Editor-Dateien gleich benannte Hilfen im anonymen Namensraum haben.

### 8.36 Gebietsbosse, Beschwörer, Tunnelgräber, Bestleistung
- **Pläne:** `DA_Run_Frost` (Frostland) und `DA_Run_Ember` (Aschland) mit je 12 Schritten und eigenem Boss (Frostkönig 3800 Leben, Aschkönig 4400), eigenem Hauptmann und eigenen Kobolden (Eisbrecher, Funkenkobold, Magmabrocken). Gebaut von `-run=LABuildRun`. Fehlt ein Plan, springt der Plan des Waldes beziehungsweise Sumpfes ein.
- **Beschwörer:** `ULADuckTypeData::SummonType/SummonInterval/SummonCount/SummonLimit`. Im Feld (Fortschritt ab 500 cm) ruft er alle 8 s zwei Kobolde (80 % der Leben), höchstens 6 insgesamt. Die Gerufenen erscheinen direkt an Ort und Fortschritt (`SpawnDuck(..., AtLocation, StartProgress)`), sonst liefen sie zum Weganfang zurück. Er bleibt wie ein Bogenschütze 900 cm vor dem Tor stehen.
- **Tunnelgräber:** `DigStartDistance` (450 cm) und `DigTime` (3 s). 450 cm vor dem geschlossenen Tor gräbt er sich ein (unsichtbar, nicht zu treffen, Verhalten pausiert wie beim Vogeltransport) und taucht 520 cm hinter dem Tor auf (`IsPastGate`: das Tor hält ihn dann nicht mehr auf) und läuft zur Schatzkammer. Ein gefallenes Tor braucht er nicht.
- **Wo sie vorkommen:** Wald Welle 6 (Beschwörer) und 7 (Tunnelgräber), Sumpf Welle 4 (Tunnelgräber) und 5 (Beschwörer), Frostland Welle 3 und 4, Aschland Welle 3 und 4, in beiden Bossen.
- **Bestleistung:** `ULAMetaSave` merkt sich `BestChapter`, `BestWaves`, `BestKills` (`ULAMetaSubsystem::RecordRun`, einmal pro Run am Endbildschirm). Der Endbildschirm zeigt „NEUER REKORD!“ oder die bisherige Bestleistung.
- **Entwicklung:** `-LAEnemyDemo=Art1,Art2` (Namen ohne `DA_Duck_`) stellt Kobolde vors Tor, `-LAFailDemo` zerstört nach 10 s das Herz. Achtung: `-LAFailDemo` schreibt in das Entwicklungsprofil (`Saved/SaveGames/DDMeta.sav`).

### 8.37 Goldsenken, flachere Boss-Kurve, Bot repariert Tore
- **Goldsenken** (Turmkommando, Taste R, Block „BURG AUSBAUEN“): Herz heilen (120 Gold, +60), Herz ausbauen (150 · 1,3^Stufe Gold, +25 Höchstleben, bis Stufe 20), Tore verstärken (200 · 1,35^Stufe Gold, +25 % Torleben vom Grundwert, bis Stufe 12). Preise und Werte in `LARun` (`LARunMath.h`), Stufen im `ALAGameState` (`HeartLevel`, `GateLevel`, repliziert), Kauf über `ALARunDirector::BuyCastleUpgrade` und `Server_CastleUpgrade`. Neue Tore nach einem Burgausbau übernehmen die Torstufe (`GetGateMaxHealth`), `SyncHeartAndMines` rechnet die Herzstufe mit ein.
- **Boss-Kurve:** `LAChapter::BossHealthFactor` = `HealthFactor^0,6`; Boss-Schritte nutzen sie statt des vollen Faktors. Die Boss-Schritte der Pläne Sumpf, Frost und Asche haben Leben-Faktor 1,3; Frostkönig 3400, Aschkönig 3600 Grundleben.
- **Bot:** Repariert Tore (zerstört oder unter 60 %), solange er mindestens Kosten + 20 Gold hat (`-LABotNoRepair` schaltet das ab), und gibt übriges Gold nach den Türmen für die Goldsenken aus. Die Balance-Zeile zeigt jetzt „Tore x/y“ mit der echten Zahl. `-LAStartChapter=N` und `-LAStartGold=G` starten Läufe im späteren Kapitel.
- **Messung (Bot, geübt, Zeitraffer 4 bis 5):** Von sechs Läufen scheitern fünf in Kapitel 1 an Welle 4 bis zum Koboldhauptmann, auch ohne Tor-Reparatur; ein Lauf schaffte Kapitel 1 und fast Kapitel 2. Die Streuung ist groß, ein einzelner Lauf sagt wenig.
