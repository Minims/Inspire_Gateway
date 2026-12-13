# Cellier et Dressing en Zigbee

Le nRF52840 nice!nano avec bootloader Adafruit S140 v6 rejoint ZHA ou Zigbee2MQTT comme périphérique Zigbee. Chaque pièce expose un interrupteur marche/arrêt et une commande numérique. Un bouton Home Assistant peut appeler `number.set_value` sur l'entité de la pièce avec le code voulu.

| Code | Commande |
|---|---|
| 0 | Repos |
| 1 / 2 | Luminosité + / − |
| 3 / 4 | Plus chaud / plus froid |
| 5 | Réglage par défaut |
| 6 / 7 | Lune / cycle |
| 8 | Bouton central supplémentaire du Dressing |

Le firmware traite chaque écriture et accepte jusqu’à seize commandes en attente. Un créneau MPSL couvre le préambule et la trame d’une seule répétition. Une commande complète demande 150 répétitions. Une interruption de rafale est signalée dans le journal USB. L’interrupteur indique la dernière commande acceptée. Les plafonniers ne renvoient pas leur état et cette version écoute Zigbee entre les émissions Inspire.

Depuis la racine du dépôt, avec ESPHome 2026.11.0 et un câble USB de données :

```sh
esphome compile zigbee/inspire-zigbee.yaml
esphome upload zigbee/inspire-zigbee.yaml --device /dev/cu.usbmodem1101
```

Adapter le port série à la machine. Ouvrir l’appairage du coordinateur pour la première association. Le réseau est conservé au redémarrage. Pour revenir au montage C6, recharger le firmware Arduino du répertoire `nRF52840` via le bootloader.
