# Test du NRF — 12 décembre 2026

Carte branchée seule en USB sur le Mac, identifiée par son bootloader comme
`nice!nano`, `Board-ID: nRF52840-nicenano`, bootloader 0.6.0 et S140 6.1.1.

Avant le flash, les vecteurs de l'application à l'adresse `0x26000` étaient
effacés (`FFFFFFFF`). La présence du disque `NICENANO` indiquait le bootloader,
pas une application Inspire en fonctionnement. Une sauvegarde de
`CURRENT.UF2` et `INFO_UF2.TXT` est conservée dans `/tmp/inspire-nrf-backup/`
sur ce Mac (répertoire temporaire, à copier ailleurs pour une conservation durable).

Le firmware de ce dépôt, avec la commande USB `STATUS`, a été compilé avec
Adafruit nRF52 1.7.0 / `adafruit:nrf52:feather52840`, puis chargé en UF2.
Les adresses du fichier UF2 ont été contrôlées : uniquement l'application,
aucune écriture du bootloader ou du SoftDevice.

Le test `tests/nrf_usb.py` a réussi sur `/dev/cu.usbmodem1101` :

```text
STATUS firmware=inspire-gateway part=00052840 uptime_ms=17923 hfclk=00010001 radio_state=3 rx=0 tx=0 scan=0
STATUS firmware=inspire-gateway part=00052840 uptime_ms=18176 hfclk=00010001 radio_state=3 rx=0 tx=0 scan=0
```

Cela valide la communication USB, l'identité du silicium, l'exécution de la
boucle principale, le quartz haute fréquence et l'entrée en réception radio.
Cela ne valide pas à lui seul l'antenne, la réception d'une télécommande,
l'émission RF ou le câblage UART entre les cartes.

## Essai de réception avec la télécommande

Une capture de 90 secondes a ensuite été réalisée avec `SCAN ON`, qui alterne
les deux protocoles du dépôt. L'utilisateur a confirmé avoir effectué les
appuis demandés pendant l'écoute. Résultat : **aucune trame reçue**.

```text
STATUS firmware=inspire-gateway part=00052840 uptime_ms=148586 hfclk=00010001 radio_state=3 rx=0 tx=0 scan=1
STATUS firmware=inspire-gateway part=00052840 uptime_ms=238595 hfclk=00010001 radio_state=3 rx=0 tx=0 scan=1
STATUS firmware=inspire-gateway part=00052840 uptime_ms=238596 hfclk=00010001 radio_state=3 rx=0 tx=0 scan=0
```

Le compteur RX est resté à zéro, le firmware a continué de répondre, aucune
émission n'a eu lieu et le mode de réception initial a été rétabli. La référence
de la télécommande et son fonctionnement avec la lampe restent à confirmer.
Ce résultat ne distingue pas une incompatibilité de protocole/adresse d'un
problème matériel RF ; il ne permet pas de déclarer le NRF défectueux.

## Vérifications logicielles

Les deux tests C++ du dépôt passent également. Les compilations ont réussi :

- NRF : 66 424 octets de programme, 10 680 octets de variables globales.
- ESP32-C6 avec USB CDC : 1 124 026 octets de programme, 50 140 octets de variables
  globales, core ESP32 3.3.12, ArduinoJson 7.4.3 et PubSubClient 2.8.

Le C6 n'a pas été flashé ni testé matériellement lors de ces vérifications.
