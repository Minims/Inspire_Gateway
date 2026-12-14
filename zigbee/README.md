# Inspire GDANSK sur nRF52840

Le nRF52840 pilote les plafonniers directement, sans ESP32. ESPHome assure le démarrage et l’USB. Le composant `inspire_tx` déclare deux lampes Zigbee auprès de ZBOSS avec les clusters On/Off, Level Control et Color Control.

| Pièce | Endpoint lampe | Endpoint Analog Output | Boutons Home Assistant |
|---|---|---|---|
| Cellier | 1 | 3 | Défaut, Lune, Cycle, Centre |
| Dressing | 2 | 4 | Défaut, Lune, Cycle, Centre |

## Personnaliser les deux lampes

Modifier [inspire-zigbee.yaml](inspire-zigbee.yaml) puis recompiler. L’ordre dans `inspire_tx.lamps` détermine les endpoints. Les réglages s’appliquent à la radio Inspire, indépendamment du canal du réseau Zigbee.

| Paramètre | Utilisation |
|---|---|
| `name` | Modifier `first_name` et `second_name` dans les substitutions. Choisir deux noms distincts après conversion en minuscules sans accents. |
| `channel` ou `frequency` | Renseigner un seul des deux. Le canal 7 correspond à `2407 MHz`. La fréquence vaut 2 400 MHz plus le canal entier de 0 à 83. |
| `address` | Adresse matérielle sur cinq octets, par exemple `"4E22C32B40"`. Les trames enregistrées restent inchangées. |
| `remote_id` | Identifiant sur quatre octets qui sélectionne les trames de la télécommande. Le Cellier utilise `"C0D786D0"` et le Dressing `"70145359"`. |

Une nouvelle télécommande nécessite ses dix trames dans [alex_remotes_frames.h](../nRF52840/src/protocols/alex_remotes_frames.h). Le composant arrête les émissions au démarrage si une commande manque.

ESPHome produit le convertisseur associé dans `.esphome/build/inspire-zigbee/inspire-duo.mjs` à côté du YAML avec les chemins de compilation par défaut. Après un renommage, installer cette version dans Zigbee2MQTT et vérifier les automatisations Home Assistant qui utilisent les anciens noms.

## Installation

Pour compiler hors du dépôt, copier uniquement [inspire-zigbee.yaml](inspire-zigbee.yaml) dans le dossier ESPHome. ESPHome récupère `inspire_tx`, les fichiers radio et le modèle de convertisseur depuis la branche `main` de [Minims/Inspire_Gateway](https://github.com/Minims/Inspire_Gateway). La première compilation nécessite un accès à GitHub. Pour tester une modification locale dans le dépôt, remplacer le bloc `external_components` par `external_components: [{source: components}]`.

1. Installer [inspire-duo.mjs](inspire-duo.mjs) comme [convertisseur externe Zigbee2MQTT](https://www.zigbee2mqtt.io/advanced/more/external_converters.html) dans le répertoire `external_converters` du dossier de données. Le chargement du JavaScript externe doit être autorisé dans Zigbee2MQTT. Vérifier le chargement du convertisseur au démarrage.
2. Sur le nice!nano avec bootloader Adafruit S140 v6, copier le fichier UF2 sur le volume du bootloader après un double reset. Si seul le port série apparaît, utiliser le téléversement ESPHome ci-dessous.
3. Pour une première association, ouvrir l’appairage. Pour une passerelle déjà associée, mettre à jour le convertisseur puis le firmware et relancer l’interview Zigbee2MQTT. Le fabricant est `Inspire` et le modèle est `GDANSK`. Le convertisseur reconnaît aussi l’ancien modèle `Inspire-Duo`.
4. Vérifier la présence de deux lampes et de huit boutons dans Home Assistant. Tester d’abord marche et arrêt sur chaque pièce, puis un curseur à la fois.

Pour reconstruire et téléverser depuis la racine du dépôt avec ESPHome 2026.11.0, adapter le port USB puis exécuter les commandes suivantes.

```sh
esphome compile zigbee/inspire-zigbee.yaml
esphome upload zigbee/inspire-zigbee.yaml --device /dev/cu.usbmodem1101
```

Pour revenir au montage C6, recharger le firmware Arduino du répertoire `nRF52840` via le bootloader.

## Comportement des commandes

Les valeurs affichées représentent les consignes. La radio Inspire ne fournit aucun retour d’état. Les trames capturées règlent chaque axe par appuis successifs. Le firmware suppose **10 intervalles** et une plage de **153 à 370 mireds** (environ 2 700 à 6 500 K). Ces hypothèses restent à mesurer sur les deux plafonniers. Les constantes sont dans [commands.h](components/inspire_tx/commands.h). Les deux télécommandes utilisent la trame `40 E0 28 A6 B3 65 0A FC` pour augmenter la luminosité et `66 0C 7F 15 4A B2 29 29` pour la diminuer.

Le démarrage ne déclenche aucune émission Inspire. Au premier réglage de chaque axe, le firmware envoie dix appuis vers la butée la plus proche puis revient à la consigne. Compter environ 7 à 10 secondes par axe pour ce recalage, avec un passage visible par l’extrême. Les réglages suivants utilisent la différence estimée. Un nouveau déplacement du curseur remplace la cible précédente. L’arrêt ou un bouton annule les réglages en attente pour la pièce et invalide l’estimation. Après utilisation de la télécommande physique, éteindre puis rallumer depuis Zigbee et régler de nouveau les curseurs.

Les boutons écrivent dans `presentValue` du cluster Analog Output. Les codes 5, 6, 7 et 8 correspondent à Défaut, Lune, Cycle et Centre. Les codes 1 à 4 restent utilisables pour les essais de luminosité +, luminosité −, plus chaud et plus froid. Le code 0 est neutre.

La trame de `cellier_centre` est reconstruite à partir du bouton Centre du Dressing et des neuf commandes communes aux deux télécommandes. Son fonctionnement reste à vérifier sur le plafonnier du Cellier.

Le convertisseur laisse Zigbee2MQTT suivre les consignes sans demander de rapports périodiques de luminosité ou de température. Le nRF a refusé la configuration du rapport de luminosité lors des essais. Une mise à jour de `last_seen` indique une communication Zigbee et ne signifie pas que la lampe a reçu une commande.

Le firmware maintient la LED utilisateur P0.15 éteinte. Sur [certains clones nice!nano](https://revspace.nl/NRF52840), la LED bleue clignote rapidement ou irrégulièrement en USB sans batterie. Si elle est reliée au chargeur, le firmware ne peut pas la couper.

Le journal USB indique `Sent 150 frames` pour une rafale achevée. Une interruption après émission partielle annule le réglage de l’axe concerné. Le journal ne confirme pas la réception par la lampe.
