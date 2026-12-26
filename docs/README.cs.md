# Český návod: Photoshop a Radeon pod Wine

Toto je **veřejný zdrojový projekt**, ne kopie Photoshopu ani hotový instalátor.
Každý použije vlastní licencovanou instalaci Adobe a vlastní dovolené zdroje
případných součástí Microsoftu. Zdrojové opravy, postup a kontrolní testy jsou
v repozitáři; binárky Adobe a Windows, modely, písma a fotky nejsou přibalené.
Všechny cesty se nastavují lokálně, žádná nemusí mířit na cizí účet nebo disk.

Na ověřeném PC sestava poznala RX 6950 XT, zobrazila histogram v Camera Raw
a zvládla CR3, masku Obloha a AI odšum. Není zaručená plná podpora všech GPU,
filtrů nebo cloudových funkcí. Oprava odhadu paměti DXCore je prototyp pro
konkrétní RX 6950 XT, ne univerzální profil pro všechny karty.

1. Projdi [sestavení a spouštění](build.md).
2. Vyplň vlastní `local.json` podle příkladu. Nikdy ho nepřidávej do Gitu.
3. Nejdřív spusť diagnostiku `--verify-gpu`, potom editor.
4. Výstupy ukládej do běžných linuxových složek, dostupných z Wine přes Z:.
5. Ověř v **Předvolby → Výkon** skutečný název GPU a otevři vlastní testovací RAW.

Nepublikuj soukromou složku pro obnovu programu, zálohu Wine ani žádná
přihlašovací data. Viz [licence](licenses.md).
