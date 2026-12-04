#pragma once

// Beredskap: a short Norwegian handbook for emergencies, built into the
// firmware so it is there without an SD card or a net. Written for WaddleOS
// from the advice of DSB, Norsk resuscitasjonsråd, Giftinformasjonen (FHI),
// DSA and Oslo kommune; the sources are the last chapter. Paragraphs are
// separated by a blank line; a line starting with "- " is a point in a list.

namespace beredskap {

struct Chapter {
  const char* title;
  const char* text;
};

inline constexpr Chapter CHAPTERS[] = {
    {"Nødnumre",
     "- 113 Ambulanse: liv og helse i fare.\n"
     "- 112 Politi.\n"
     "- 110 Brann, røyk, ulykker med farlige stoffer.\n"
     "- 116 117 Legevakt: sykdom og skade som ikke kan vente til fastlegen.\n"
     "- 22 59 13 00 Giftinformasjonen, hele døgnet. Ved alvorlige symptomer: ring 113.\n\n"
     "Si hvor du er først, så hva som har skjedd. Svar på spørsmålene og legg ikke på før du får beskjed.\n\n"
     "Uten dekning hos din egen operatør kan nødnumrene ofte nås gjennom andre nett. Flytt deg høyere opp "
     "hvis du ikke kommer gjennom, og bruk "
     "SOS på Waddle-enheten (hold IO48 i 3 sekunder) så gruppa ser hvor du er."},

    {"Livløs person (HLR)",
     "1. Sjekk om personen svarer: rist forsiktig i skuldrene og snakk høyt.\n\n"
     "2. Ingen respons: rop på hjelp. Åpne luftveiene: en hånd på pannen, løft haken med to fingre.\n\n"
     "3. Se, lytt og kjenn etter normal pust i opptil 10 sekunder.\n\n"
     "4. Puster ikke normalt: ring 113 (sett telefonen på høyttaler) og be noen hente hjertestarter.\n\n"
     "5. Start HLR: 30 trykk midt på brystet, 5 til 6 cm dypt, 100 til 120 i minuttet. Så 2 innblåsninger. "
     "Fortsett 30:2 uten pauser til hjelpen kommer eller personen våkner. Kan du ikke gi innblåsninger, gi "
     "bare trykk.\n\n"
     "6. Hjertestarter: slå den på og gjør som den sier. Fortsett HLR mens den lades.\n\n"
     "Puster personen normalt, men er bevisstløs: legg i stabilt sideleie, hold luftveiene åpne og sjekk pusten "
     "jevnlig til hjelpen kommer."},

    {"Kraftig blødning",
     "- Trykk hardt rett på såret med hånden eller en kompress. Hold trykket i minst 10 minutter uten å kikke.\n"
     "- Løft armen eller beinet høyt hvis det går.\n"
     "- Legg på en stram trykkbandasje. Gjennomblødd: legg mer utenpå, ikke ta av.\n"
     "- Livstruende blødning i arm eller bein som ikke stopper med trykk: stram et belte eller en "
     "tourniquet over såret og noter klokkeslettet.\n"
     "- Ring 113. Legg personen ned og hold vedkommende varm (fare for sjokk)."},

    {"Sjokk og nedkjøling",
     "Sjokk: blek, kald og klam hud, rask puls, uro eller forvirring. Legg personen ned med beina litt hevet, "
     "hold varm, gi ikke mat eller drikke. Ring 113.\n\n"
     "Nedkjøling: skjelving, stive bevegelser, sløvhet. Kom i ly for vind og væte, isoler mot bakken, skift til "
     "tørre klær og pakk inn hele kroppen, også hodet. Gi varm, søt drikke bare hvis personen er våken og kan "
     "svelge. Håndter en sterkt nedkjølt person forsiktig og hold vedkommende liggende. Slutter skjelvingen "
     "mens personen blir sløvere, er det alvorlig: ring 113.\n\n"
     "Forfrysninger: varm opp med kroppsvarme, ikke gni. Ikke tin opp hvis det kan fryse igjen."},

    {"Brannskader",
     "- Kjøl ned straks med lunkent vann (ca. 20 grader) i minst 20 minutter.\n"
     "- Ta av klær og smykker som ikke sitter fast i huden.\n"
     "- Dekk med rent, fuktig tøy eller plastfolie. Ikke stikk hull på blemmer.\n"
     "- Ring 113 ved store brannskader, brannskade i ansikt, hender, kjønnsorganer, ved pustebesvær etter "
     "røyk, og hos små barn."},

    {"Kvelning og fremmedlegeme",
     "Kan personen hoste, oppmuntre til hosting.\n\n"
     "Kan personen ikke hoste, snakke eller puste:\n"
     "- Gi opptil 5 kraftige slag mellom skulderbladene med personen foroverbøyd.\n"
     "- Hjelper ikke det: gi opptil 5 støt mot magen (stå bak, knyttneve over navlen, rykk innover og opp).\n"
     "- Veksle mellom 5 slag og 5 støt. Ring 113.\n"
     "- Blir personen livløs: start HLR."},

    {"Hjerteinfarkt og hjerneslag",
     "Hjerteinfarkt: trykkende smerte i brystet som kan stråle ut i arm, kjeve eller rygg, ofte med kvalme og "
     "kaldsvette. Ring 113 straks. La personen sitte eller halvsitte og hvile.\n\n"
     "Hjerneslag: tenk prate, smile, løfte.\n"
     "- Prate: snøvlete tale eller finner ikke ordene.\n"
     "- Smile: skjevt smil, munnviken henger.\n"
     "- Løfte: klarer ikke løfte begge armene.\n"
     "Ett av tegnene er nok: ring 113 straks og noter når symptomene begynte."},

    {"Allergi og forgiftning",
     "Alvorlig allergisk reaksjon: hevelse i ansikt og hals, pustebesvær, svimmelhet. Har personen "
     "adrenalinpenn, sett den i utsiden av låret. Ring 113. Legg ned med hevede bein, eller la sitte ved "
     "pustebesvær.\n\n"
     "Forgiftning: ring Giftinformasjonen på 22 59 13 00. Ha emballasjen klar. Ikke fremkall brekninger. "
     "Ved alvorlige symptomer (bevisstløs, pustebesvær, kramper): ring 113."},

    {"Beinbrudd og skader",
     "- Hold det skadde stedet i ro og støtt det i stillingen du finner det.\n"
     "- Åpent brudd: dekk såret rent, ikke press beinet tilbake.\n"
     "- Mistenkt skade på nakke eller rygg (fall, trafikk): ikke flytt personen med mindre det er fare på "
     "stedet. Hold hodet i ro og ring 113.\n"
     "- Hodeskade: følg med på bevissthet og pust i timene etterpå. Ring 116 117 eller 113 ved forverring."},

    {"Egenberedskap i en uke",
     "DSB råder hver husstand til å klare seg selv i en uke ved en krise.\n\n"
     "- Vann: minst 3 liter per person per døgn, 21 liter for en uke.\n"
     "- Mat som tåler lagring uten kjøling: hermetikk, knekkebrød, havregryn, tørket frukt, nøtter, sjokolade. "
     "Husk dyrene.\n"
     "- Varme og lys: varmt tøy, ullpledd, sovepose, lommelykt, stearinlys, fyrstikker, batterier.\n"
     "- Matlaging uten strøm: stormkjøkken, primus eller grill med brensel. Aldri innendørs uten god lufting.\n"
     "- DAB+-radio på batteri, sveiv eller sol. NRK P1 er beredskapskanalen.\n"
     "- Legemidler du bruker til en uke, førstehjelpsskrin.\n"
     "- Kontanter og flere betalingskort.\n"
     "- Viktige telefonnumre på papir.\n"
     "- Jodtabletter hvis noen i husstanden er under 40, gravide eller ammer.\n"
     "- Hygiene: våtservietter, håndsprit, toalettpapir, søppelsekker.\n\n"
     "Snakk med naboer, familie og venner på forhånd om hvem som sjekker på hvem."},

    {"Strømbrudd og uten nett",
     "- Hør NRK P1 på DAB+-radio. Den sender viktige meldinger fra myndighetene.\n"
     "- Spar mobilbatteriet: skru ned lysstyrken og slå av det du ikke trenger. Lad fra bil eller powerbank.\n"
     "- Hold dører lukket og samle deg i ett rom for å holde på varmen.\n"
     "- Fryseren holder seg kald et døgn eller to hvis du ikke åpner den.\n"
     "- Vann: står vannverket, kan vannet bli usikkert. Kok vann i ett minutt hvis kommunen sier det.\n"
     "- Waddle-enhetene virker uten mobilnett og internett: meldinger, kart og SOS går over LoRa."},

    {"Varsling og tilfluktsrom",
     "Tyfonene (sirenene) har tre signaler:\n"
     "- Viktig melding, søk informasjon: tre serier med tre støt, ett minutt mellom seriene. Slå på NRK P1 "
     "og sjekk nettsidene til kommunen og politiet.\n"
     "- Flyalarm: korte støt i omtrent ett minutt. Søk dekning straks.\n"
     "- Faren over: ett langt støt på omtrent et halvt minutt.\n"
     "Tyfonene testes klokken 12 andre onsdag i januar og juni.\n\n"
     "Nødvarsel kan også komme som melding på mobilen, med lyd selv om telefonen er på lydløs.\n\n"
     "Tilfluktsrom: det første valget er et trygt sted i bygningen du er i, borte fra vinduer, helst i "
     "kjeller eller midt i bygget. Offentlige tilfluktsrom er for dem som er i nærheten når myndighetene "
     "ber om det. Oslo kommune har oversikt over offentlige tilfluktsrom på oslo.kommune.no/beredskap. "
     "Last den gjerne ned før det trengs.\n\n"
     "Atomhendelse: gå inn, lukk vinduer og dører, slå av ventilasjon. Ta jodtabletter bare når myndighetene "
     "ber om det."},

    {"Evakuering",
     "Politiet bestemmer og gir beskjed om evakuering. Kommunen tar seg av bolig, helse og omsorg for de som "
     "er evakuert, og kan åpne et evakuerte- og pårørendesenter.\n\n"
     "Du har selv ansvar for transport, husly og mat så langt du klarer. Ha en sekk klar med legemidler, "
     "klær for et par døgn, lader og powerbank, kontanter, kopi av viktige papirer og Waddle-enheten."},

    {"Oslo og Akershus",
     "- Oslo legevakt: Trondheimsveien 233, ved Aker sykehus. Åpen hele døgnet. Ring 116 117 først. "
     "Døgnåpent apotek i samme bygg.\n"
     "- Akershus: ring 116 117, så settes du over til legevakten i kommunen du er i.\n"
     "- Store akuttsykehus: Oslo universitetssykehus (Ullevål og Rikshospitalet), Akershus "
     "universitetssykehus (Ahus) på Lørenskog, Bærum sykehus i Sandvika.\n"
     "- Statsforvalteren i Østfold, Buskerud, Oslo og Akershus samordner beredskapen i regionen.\n"
     "- Oslo kommune: oslo.kommune.no/beredskap har tilfluktsrom, evakuering og varsling.\n"
     "- Kommunen der du bor har egne beredskapssider. Skriv ned nummeret til kommunens sentralbord."},

    {"Kilder",
     "Skrevet for WaddleOS ut fra disse kildene, sjekket desember 2026. Dette er ingen erstatning for et "
     "førstehjelpskurs.\n\n"
     "- DSB og sikkerhverdag.no: råd om egenberedskap (en uke), varsling, DAB-radio.\n"
     "- Norsk resuscitasjonsråd (NRR): retningslinjer for HLR for voksne.\n"
     "- Giftinformasjonen, Folkehelseinstituttet: fhi.no/giftinformasjonen.\n"
     "- Direktoratet for strålevern og atomsikkerhet (DSA): jodtabletter.\n"
     "- Oslo kommune: oslo.kommune.no/beredskap og legevakt.\n"
     "- Statsforvalteren: nødvarsel og varslingsprøver.\n"
     "- Store norske leksikon: Sivilforsvarets varslingssignaler."},
};

inline constexpr int CHAPTER_COUNT = sizeof(CHAPTERS) / sizeof(CHAPTERS[0]);

}  // namespace beredskap
