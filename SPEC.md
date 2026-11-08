# SPÅN – spec

Phunkshunz AUDIO · MASKINHALLEN · ersätter MASUGN i det här repot.

**En mening:** SPÅN hackar vilket ljud som helst till hundratals småbitar och bygger 90/00-tals minimal techno av dem, som förändras lite hela tiden så att loopen aldrig hinner bli en fälla.

**Grundregeln:** du väljer, maskinen pillar. Max 8 stora rattar per sida. Ingen ratt kan stå fel. Kick och sub kan aldrig förstöras.

Plattform: VST3 + AU + Standalone, macOS 11+, Intel och Apple Silicon. Ingen Windows. JUCE 8, samma CMake-upplägg som syskonen. Instrument (IS_SYNTH TRUE), startar och stannar med Bitwigs play/stop, följer värdens tempo och taktposition.

---

## 1. Ljudkällor

### Radiosökaren
- Dra in en fil, en mapp eller ett helt bibliotek på en gång (wav, aiff, flac, mp3). Mappar läses rekursivt.
- Allt hackas till **spån**: småbitar på 5–400 ms, klippta vid transienter och nollgenomgångar, med mjuka kanter (1–3 ms fades) så att inget klickar fel.
- Varje spån analyseras och sorteras automatiskt i fem lådor: **KLICK** (kort, ljust, hårt), **TICK** (kort, metalliskt, hat-aktigt), **RÖST** (formanter, vokaler), **TON** (tydlig tonhöjd), **BRUS** (luft, sus, textur).
- Analysen: spektral tyngdpunkt, brusighet (spectral flatness), längd, attacktid, tonhöjd (YIN). Ingen AI-tjänst, inga API-nycklar, allt räknas lokalt.
- Max 2000 spån i minnet. Sparas i plugin-statet som referenser till filerna plus en cache (ingen inbäddning av stora filer i projektet).

### Radio-läget (det lilla extra)
- Knappen **RADIO** vrider "rattarna" åt dig: den väljer slumpmässigt en ny källfil ur biblioteket var N:e takt och hackar den i bakgrunden, exakt som Akufen skannade radion. Nya spån fasas in i lådorna, gamla fasas ut.
- **Inbyggd radio** när inget bibliotek är laddat: ett fabriksbibliotek med egenproducerat råmaterial (röster, perkussion, bruskällor, synthfragment) så att pluginet låter direkt.

### Spökspåret
- SPÅN spelar hela tiden in sitt eget utljud. Ett spöke klipper ut bitar ur de senaste 2 minuterna och lägger dem i lådorna, baklänges eller nedpitchade, låga i mixen. Musiken äter sig själv.
- Tar också emot ljud från **VENTIL** via Slingan (se VENTIL-specen).

---

## 2. Spåren (8 st)

| # | Spår | Roll | Muterar? |
|---|------|------|----------|
| 1 | **KICK** | Ankaret. Syntetisk 909-kick med tonhöjd, klick och längd. | Nej, aldrig |
| 2 | **BAS** | Mono-sub med halvstegs-glid | Ja, försiktigt |
| 3 | **KLICK** | spån ur KLICK-lådan | Ja |
| 4 | **TICK** | hats ur TICK-lådan | Ja |
| 5 | **RÖST** | mikrosamplade röster, Akufen-stil | Ja |
| 6 | **TON** | korta toner och stabs, låsta i tonart | Ja |
| 7 | **LUFT** | brus, reverbsvansar, textur | Ja, långsamt |
| 8 | **SPÖKE** | eget utljud, baklänges | Ja |

Varje spår har bara fyra rattar på framsidan: **NIVÅ, DRIFT, TÄTHET, FÄRG**. Resten bor i en dold "verkstad" som man öppnar om man vill.

---

## 3. Rullen (motorn som aldrig stänger loopen)

Ingen mönsterlängd, inget loop-slut. Varje spår är en **rulle** som spelas framåt i tiden.

- **DRIFT** (per spår): hur mycket spåret får ändras per 8 takter. 0 = står helt still. 100 = byter något varje takt.
- Ändringarna är **små och musikaliska**, aldrig slumpkaos:
  - flytta en träff en 16-del
  - byta ett spån mot ett syskon ur samma låda
  - ändra ett ghost-slag
  - lägga till eller ta bort en enda träff
  - öppna eller stänga filtret lite
  - låta basen glida ett halvt tonsteg
- **Minne:** rullen kommer ihåg de 16 senaste varianterna och återvänder ibland till en gammal. Det är det som gör att det känns komponerat och inte slumpat.
- **Polymeter:** varje spår kan ha egen cykel (3–17 steg). Skevt, men allt landar på ettan var 4:e, 8:e eller 16:e takt (inställbart). Samma "skeva otakter som alltid faller i takt" som i resten av serien.
- **Euklidiska frön:** varje spår startar från ett euklidiskt mönster (träffar/steg/rotation) som rullen sedan muterar.

### NÄSTA / FRYS / TILLBAKA
- **NÄSTA** (stor knapp): ny variant av allt, med samma känsla (samma tonart, samma groove-DNA, samma klangfärg). En knapp per spår också.
- **FRYS** (per spår): låser spåret exakt som det är. DRIFT stängs av tills du släpper.
- **TILLBAKA:** stega bakåt genom de 16 senaste varianterna. Inget går förlorat.
- **ARV:** håll FRYS och tryck NÄSTA = nya varianter som ärver mer av det frysta (gen-tänk).

---

## 4. Groove-DNA

En väljare med svängprofiler. Varje profil = mikrotiming per 16-del + velocitymönster + ghost-sannolikhet.

1. **909 RAK** – maskinrakt, 50 %
2. **909 SHUFFLE** – klassisk 909-shuffle
3. **SLAPP SAMPLER** – lös samplerkänsla, 54–58 %
4. **BERUSAD GUNG** – lös, berusad, slag som hänger efter
5. **MIKROHUS** – tight, men med drag på hatsen
6. **ROMINIMAL** – långa, hypnotiska, lite framåtlutad
7. **DETROIT** – tung på 2:an och 4:an
8. **EGEN** – dra in ett trumloop, SPÅN plockar ut dess sväng

**SVÄNG**-ratten blandar från rakt (0) till fullt DNA (100) och lite förbi (120) för extra fylla.

---

## 5. Halvstegs-basen

- Mono, sinus/triangel + lite överton, under 120 Hz alltid mono.
- Spelar korta, rullande figurer i tonarten.
- **GLID:** sannolikheten att basen vid rätt tillfälle (oftast inför en 8-, 16- eller 32-takt) glider ett halvt tonsteg upp eller ner och sedan tillbaka. Den lilla dramaturgin som ersätter dropen.
- **TONART:** väljs en gång (eller följer MIDI-ton du håller). Alla TON-spån och basen pitchas in i den.

---

## 6. Golvgaranti

Gäller hela tiden och går inte att stänga av:
- Kick och bas ligger alltid i fas, basen duckas automatiskt för kicken (inbyggd sidechain, mjuk pump).
- Allt under 120 Hz blir mono.
- En mjuk limiter på utgången, aldrig över −0,3 dBFS.
- **Lyssnaren:** om för många spår spelar samtidigt i samma frekvensområde sänks det minst viktiga en aning. Ren regelbaserad logik, ingen extern AI.

---

## 7. Bågen (arrangemang utan att arrangera)

Det här löser "jag har en loop men ingen låt".

- **BÅGE**-ratten: 0 = statiskt jam. Upp = SPÅN kör en lång kurva över tid.
- **LÄNGD:** 6, 10, 20 eller 45 minuter (45 = Villalobos-läge).
- Kurvan styr i bakgrunden: hur många spår som spelar, hur öppna filtren är, hur tätt det är och hur mycket DRIFT som tillåts.
- **LUCKA:** minimal handlar om att ta bort. Bågen gör hellre luckor (tystar ett spår 4–16 takter) än lägger till nya lager.
- Bågen följer värdens taktposition, så samma ställe i låten låter likadant varje gång du spelar från början (deterministiskt frö per projekt). Du kan alltså arrangera i DAW:en ovanpå om du vill.

---

## 8. Alltid-på-inspelning (GULD)

- SPÅN spelar hela tiden in de senaste **20 minuterna** (stereo, i RAM, ca 460 MB vid 48 kHz; minskas automatiskt om minnet är trångt).
- Tidslinje längst ner med vågform. Markera ett område och **dra ut det** direkt till Bitwig som wav.
- **GULD**-knapp: tryck när något låter magiskt, så sätts ett bokmärke. Bokmärkena syns på tidslinjen.
- **Spara mönster:** samma bokmärke sparar även rullens tillstånd, så att du kan återskapa exakt det ögonblicket och spela vidare från det.
- Dra ut som MIDI också (ett MIDI-spår per SPÅN-spår), så att du kan bygga vidare i andra plugins som BETONG eller KOLV.

---

## 9. Färg (90/00-tals-tonen)

Per spår och globalt:
- **ÅLDER:** samplarläge. NY (rent) / MJUK 12 (12-bit, mjuk aliasing) / GRUS 12 (12-bit, 26 kHz, grovt) / VARM (varm, lite komprimerad).
- **SKIVA:** vinylsus och lätt wow, väldigt diskret.
- **BAND:** bandmättnad på summan.

---

## 10. Gränssnitt

Samma familj som syskonen: mörk bakgrund, Docklands-logga uppe till vänster (klick = Om-sidan), stora rattar.

**Färg:** "spån från svarvning" – mörkt stål med en kopparglöd.
- ground `#111214`, panel `#191b1e`, raised `#22252a`
- huvudfärg koppar `#e07a3c`, accent mässing `#e8c25a`, kall stålblå `#7fa6c4`, text `#dcd8d0`

**Layout (1000×640, skalbar 75–150 %):**
- **Överst:** logga · TONART · GROOVE-DNA · SVÄNG · BÅGE · LÄNGD · RADIO · stora **NÄSTA**
- **Mitten:** de 8 spåren som liggande remsor. Varje remsa visar rullen som en glidande rad av små spån-markeringar som rör sig förbi en fast spelhuvudlinje (man *ser* att det aldrig upprepas), plus NIVÅ/DRIFT/TÄTHET/FÄRG och FRYS/NÄSTA.
- **Höger:** lådorna (KLICK, TICK, RÖST, TON, BRUS) som fem högar med räknare. Dra in filer här.
- **Botten:** GULD-tidslinjen med vågform och bokmärken.
- **Verkstad** (fäll ut): alla detaljparametrar per spår.

Tydliga, stora texter. Inga små menyer i flera nivåer. Allt viktigt syns direkt.

---

## 11. Presets

64 fabriksljud i 8 grupper: SNETT, LEKSTUGA, PACKAT, LINDANS, MINSTA, ROMINIMAL, DUB, MASKINHALLEN. Presetnamn på svenska och industritema. Presets sparar inställningar och val av inbyggt råmaterial, inte dina egna filer.

---

## 12. Byggsteg

Varje steg ska gå att bygga och testa för sig.

1. **Spec** (den här filen) ✅
2. **Radiosökaren + ljudmotor:** filimport, hackning, analys, lådor, uppspelning av spån, KICK och BAS. Standalone kan spela.
3. **Rullen:** euklidiska frön, DRIFT-mutationer, minne, polymeter, NÄSTA/FRYS/TILLBAKA/ARV, groove-DNA, halvstegs-glid.
4. **Golvgaranti, Bågen, GULD-inspelning och gränssnitt.**
5. (VENTIL byggs i sitt eget repo, se dess SPEC.md.)
6. **Slingan** mot VENTIL, presets, manual (HTML → PDF som syskonen).
7. **macOS-bygge** i GitHub Actions (Windows-jobbet tas bort), README, Payhip-text.

## 13. Tekniska anteckningar

- Ljudtråden får aldrig allokera minne eller låsa. Hackning och analys sker i en bakgrundstråd; färdiga spån byts in med en atomisk pekare.
- All slump styrs av ett frö (projekt-ID + takt), så att uppspelning från samma position blir identisk.
- Tidslinjen/rullen räknas i värdens PPQ-position, inte i egna klockor.
- PLUGIN_CODE: `Span`, BUNDLE_ID `com.phunkshunz.span`, PRODUCT_NAME `SPÅN` (filnamn `SPAN` för säkerhets skull).

## SPÅN 2 (november 2026)

Allt nytt sitter längst ner i LÅDOR och är av från början, så gamla låtar låter exakt som förut (testat: AUTO hackar sampel för sampel som SPÅN 1).

- **KÄLLA**: hur nytt ljud hackas, för filer, spöket och sidokedjan. AUTO (som förut), TRUMMOR (korta, täta slag), SYNT (hela toner, tonala bitar till TON), RÖST (stavelser till RÖST), PAD (långa mjuka korn till TON/BRUS), LOOP (åttondelar i värdens tempo).
- **SIDOKEDJA**: SPÅN har en sidokedjeingång. Spökets källa SIDOKEDJA klipper spån ur det som skickas in (senaste 30 sekunderna). "IN ✓" visar att ljud kommer fram.
- **ÄTA**: var 8:e sekund sprids spökets mat ut i de fem lådorna. 4–25 % av spånen byts i varje låda som fick minst tre nya, så lådorna behåller sin storlek och karaktär.
- **SVAR**: spånspåren (KLICK till SPÖKE) duckas upp till 92 % när sidokedjan spelar. Kick och bas rörs aldrig. Tyst sidokedja ändrar ingenting.
- **SPELA MIDI**: C1–G1 slår an de åtta spåren med det spån de spelar just nu, från C3 och uppåt spelas TON-spånen i tonhöjd. Sampelexakt, och fungerar även när transporten står still. I det här läget följer tonarten inte MIDI.
