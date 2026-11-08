# SPÅN

Mikrosamplande minimal-maskin som VST3 och AU för macOS, och VST3 för Windows. Phunkshunz AUDIO, serien **MASKINHALLEN**. Syskon till BETONG, FUKT, FRÄS, SMIDET, SMUTS, KOLV och **VENTIL**.

SPÅN hackar vilket ljud som helst till hundratals småbitar, *spån*, sorterar dem i lådor och bygger 90/00-tals minimal techno av dem. Den ändras lite hela tiden, så loopen hinner aldrig bli en fälla. **Du väljer, maskinen pillar.** Och det landar alltid på ettan.

Hela specen finns i [SPEC.md](SPEC.md). Manualen (engelska, PDF) ligger i zip-filen.

## Ladda ner

https://github.com/phunkshunz/Span-VSTi/releases/latest/download/SPAN-macOS.zip

Ladda inte ner via den gröna knappen **Code**. Den ger bara källkoden, inte pluginet.

## Installera

Dubbelklicka på zip-filen i Hämtade filer. Öppna sedan Terminal och kör:

```
bash ~/Downloads/SPAN/installera.command
```

**Stäng Bitwig helt och starta igen.** SPÅN heter **SPAN** bland instrumenten. Kräver macOS 11 eller nyare, Intel eller Apple Silicon.

SPÅN ersätter MASUGN i det här repot. Gamla MASUGN ligger kvar i plugin-mappen tills du tar bort den själv.


## Windows

https://github.com/phunkshunz/span-vsti/releases/latest/download/SPAN-Windows.zip

1. Högerklicka på zip-filen och välj **Extrahera alla**.
2. Dubbelklicka på **installera.bat** och svara **Ja** när Windows frågar om administratör.
3. Säger Windows "Windows skyddade datorn": klicka **Mer info** och sedan **Kör ändå**.
4. Starta om din DAW. SPAN ligger i `C:\Program Files\Common Files\VST3`.

Kräver 64-bitars Windows 10 eller 11.

## Kom igång på en minut

1. Lägg SPÅN på ett instrumentspår och tryck play. Den följer Bitwigs tempo och play/stop.
2. Tryck **NÄSTA** tills något fastnar.
3. **FRYS** spåren du älskar. Tryck NÄSTA igen: resten får nya varianter som ärver känslan (ARV).
4. Dra in en mapp med egna ljud var som helst i fönstret. Dina spån tar över låda för låda.
5. När det låter magiskt: tryck **GULD** och dra **DRA UT WAV** rakt in i Bitwig.

## Vad finns i maskinen

| Del | Vad den gör |
|---|---|
| **Radiosökaren** | Hackar filer, mappar eller hela bibliotek till spån och sorterar dem i KLICK, TICK, RÖST, TON och BRUS. Lokalt, inga API-nycklar. |
| **RADIO** | Byter själv källfil var 4/8/16/32 takt, som Akufen när han skannade radion. |
| **8 spår** | KICK (ankaret, muteras aldrig), BAS, KLICK, TICK, RÖST, TON, LUFT och SPÖKE. Fyra rattar per spår, resten i VERKSTAD. |
| **Rullen** | Ingen loop. DRIFT styr hur mycket varje spår ändras. Små, musikaliska ändringar, kontrollerade mot regler per roll, och minne av de 16 senaste varianterna. |
| **NÄSTA / FRYS / TILLBAKA / ARV** | Ny variant, lås, stega bakåt, ärv det frysta. |
| **Groove-DNA** | 909 RAK, 909 SHUFFLE, SLAPP SAMPLER, BERUSAD GUNG, MIKROHUS, ROMINIMAL, DETROIT och EGEN (plockas ur ditt eget trumloop). |
| **Halvstegs-basen** | Glider ett halvt tonsteg inför frasslut. Dramaturgin som ersätter dropen. |
| **Bågen** | Lång kurva över 6, 10, 20 eller 45 minuter. Tar hellre bort än lägger till (LUCKA). |
| **GULD** | Spelar alltid in. Bokmärken, återkalla, dra ut som wav eller MIDI. |
| **Golvgaranti** | Kick och bas i fas, sidechain, mono under 120 Hz, limiter vid −0,3 dBFS, och Lyssnaren som städar när det blir trångt. |
| **Färg** | ÅLDER (NY, MJUK 12, GRUS 12, VARM), SKIVA och BAND. |
| **SLINGAN** | Ljud tillbaka från VENTIL som spöken. |
| **Slump** | En tärning på varje spår (nya inställningar och nytt mönster), en tärning på LÅDOR (nya spån), SLUMPA ALLT och ÅNGRA. Slumpen håller sig alltid inom gränser som passar spåret. |
| **SPÅN 2** | Längst ner i LÅDOR. **KÄLLA**: hur ljud hackas (AUTO, TRUMMOR, SYNT, RÖST, PAD, LOOP), så att synt, röst och pads blir hela toner och mjuka korn. **SIDOKEDJA**: skicka vilket spår som helst till SPÅN. **ÄTA**: spökets mat sprids ut i alla lådor, så att SPÅN äter ett annat spår eller sig själv. **SVAR**: spånen viker undan när sidokedjan spelar och svarar i luckorna. **SPELA MIDI**: C1–G1 slår an spåren, från C3 spelas TON-spånen i tonhöjd. Allt är av från början, gamla låtar låter exakt som förut. |
| **64 presets** | SNETT, LEKSTUGA, PACKAT, LINDANS, MINSTA, ROMINIMAL, DUB och MASKINHALLEN. |

## Bygga själv

```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="x86_64;arm64"
cmake --build build --config Release
```

JUCE 8 hämtas automatiskt. GitHub Actions bygger varje push till `main` och lägger den som senaste release.
