# MASUGN

Granulär smältugn som VST3 och AU för macOS, och VST3 för Windows. Phunkshunz AUDIO, serien **MASKINHALLEN**. Syskon till BETONG, ARMERING, FUKT, KOLV, SMUTS, VALV, SMIDET och FRÄS.

MASUGN smälter ner ljud och gjuter om det. Allt som går in, eller en fil du drar in, hamnar i **DEGELN**: åtta sekunder smält ljud. Ur degeln gjuts nytt ljud i små korn: ett moln som svävar, och tre **GJUTFORMAR** som gjuter skurar i takt. Skevt, men det landar alltid på ettan.

Den är både **effekt** och **instrument**. Lägg den på en trumbuss, en synth eller en hel låt. Eller ladda en fil och spela den med klaviaturen.

Klicka på loggan uppe till vänster för att läsa om Docklands.

## Ladda ner

Mac: https://github.com/phunkshunz/masugn-vsti/releases/latest/download/MASUGN-macOS.zip

Windows: https://github.com/phunkshunz/masugn-vsti/releases/latest/download/MASUGN-Windows.zip

Manualen (engelska, PDF) ligger i zip-filen.

Ladda inte ner via den gröna knappen **Code**. Den ger bara källkoden, inte pluginet.

## Installera på Mac

Dubbelklicka på zip-filen i Hämtade filer. Öppna sedan Terminal och kör:

```
bash ~/Downloads/MASUGN/installera.command
```

**Stäng Bitwig helt och starta igen.** Sök på MASUGN bland effekterna.

## Installera på Windows

Högerklicka på zip-filen och välj **Extrahera alla**. Dubbelklicka sedan på **installera.bat** i mappen och svara Ja.

## Obs: nya MASUGN ersätter den gamla

Den gamla MASUGN (synthen) försvinner när du installerar. Gamla projekt med den gamla MASUGN hittar inte sitt plugin. Spara gamla ljud som ljudfiler först om du vill behålla dem.

## Kom igång på en minut

1. Lägg MASUGN som effekt på ett trumspår. Tryck play.
2. Välj ett ljud i menyn uppe till vänster. Börja med **GJUT › Beat-repeat 1/8**.
3. Vrid **MIX**. Vänster är bara originalet, höger är bara ugnen.
4. Klicka **FRYS**. Degeln stannar och molnet spelar det som fanns där.
5. Klicka **ALLT** för ett helt nytt slumpat läge.

## Källan: vad som smälts

- **INGÅNG:** det som går in i effekten.
- **FIL:** en ljudfil. Klicka **LADDA FIL** eller dra in en fil var som helst i fönstret. Funkar på ett tomt spår.
- **BÅDA:** filen spelar in i degeln tillsammans med ingången.

## SMÄLTA: molnet

| Ratt | Vad den gör |
|---|---|
| TÄTHET | hur många korn per sekund |
| STORLEK | hur långt varje korn är, 8 ms till 1,5 s |
| POSITION | hur långt bak i degeln kornen hämtas (med FIL: var i filen) |
| JITTER | slumpar var varje korn hämtas |
| MOLN | molnets nivå |
| TONHÖJD | hela molnet upp eller ner, ±24 halvtoner |
| SPRIDNING | slumpar tonhöjden per korn. **SKALA** låser den till oktaver, kvinter, moll eller moll penta |
| BAKLÄNGES | hur många korn som spelas baklänges |
| STEREO | hur brett kornen sprids |

**FORM** är kornens kurva: MJUK (moln), HÅRD (tydliga bitar), SLAG (snabb attack) och BAKÅT (sugande).

## GJUTFORMAR: skurar i takt

Tre formar, var och en en euklidisk rytm. På varje slag gjuts en skur ur degeln, som beat-repeat.

- **FORM 1–3:** välj form. **PÅ** slår på den.
- **STEG, SLAG, VRID:** rytmen. 16 steg och 4 slag är fyra jämna slag.
- **TAKT:** 1/4, 1/8, 1/16, 1/16T eller 1/32.
- **BAKÅT:** var i degeln skuren hämtas: NU, 1/16 sedan, 1/8, 1/4, 1/2, 1 takt sedan eller slump.
- **LÄNGD, TON, KORN** (1–8 snabba upprepningar), **BAKLÄNGES** och **NIVÅ**.
- **ETTAN:** alla formar börjar om på steg ett varje 1, 2, 4 eller 8 takter. Skeva längder som 7 och 5 glider isär, men landar alltid på ettan.

## ÄSSJAN

- **GLÖD:** varm mättning.
- **FILTER:** vänster mörkt, höger tunt.
- **RYMD:** rumsklang.
- **OMSMÄLTNING:** kornen matas tillbaka in i degeln. Ljudet smälter om och om igen. Den kan aldrig skena.
- **SKANNA:** med FIL vandrar läshuvudet genom filen, framåt eller bakåt, i vilken fart du vill.
- **DÉJÀ VU:** slumpen låses i en slinga lika lång som ETTAN. Högt = samma variation kommer tillbaka varje gång.
- **KAOS:** slag faller bort, skurar byter plats. Ettan står kvar.

## KLAVIATUR och MIDI

Slå på **KLAVIATUR** så spelar molnet bara när du håller tangenter, i deras tonhöjd. C3 är originaltonhöjden. I Bitwig: lägg MASUGN på ett instrumentspår, eller skicka noter till den.

MIDI-gester, funkar alltid:

| Tangent | Gest |
|---|---|
| C0 | FRYS så länge du håller |
| C#0 | SMÄLT: tre gånger tätare moln |
| D0 | STELNA: inga nya korn, bara svansen |
| D#0 | BAKÅT: alla nya korn baklänges |

## 30 ljud i sex grupper

- **SMÄLT:** moln och mattor (Smältugnen, Varm dimma, Oktavmoln, Kvinter i ugnen, Mollregn, Sakta lava)
- **GJUT:** beat-repeat i takt (Beat-repeat 1/8, Stammande rullar, Takten innan, Fem mot sju, Triolsmide, Baklänges gjutning)
- **STELNA:** frysta ögonblick och eviga klanger (Fryst ögonblick, Is i degeln, Omsmältningen, Evig klang, Svävande dub)
- **SLAGG:** smutsigt och trasigt (Slaggskrot, Gnistregn, Trasig kassett, Kaos landar, Krossverket)
- **KLAVIATUR:** spela med tangenterna (Spelbar matta, Kornklocka, Oktavkör, Gjuten arpeggio)
- **LÅT:** för en hel låt som fil (Skanna låten, Remix i takt, Låten baklänges, Stillastående låt)

Filen du laddat sparas med projektet. Flyttar du filen, ladda den igen.

## Bygget

GitHub bygger automatiskt för Mac (Intel och Apple Silicon, macOS 11 och senare) och Windows varje gång något läggs på main. Varje bygge blir en release.
