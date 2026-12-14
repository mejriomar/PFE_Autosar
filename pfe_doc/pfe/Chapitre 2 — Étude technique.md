# Chapitre 2 — Étude technique

Omar Mejri · @omar · Dec 3, 2026

Ce chapitre justifie les choix techniques du socle logiciel de type AUTOSAR Classic réalisé sur la carte NUCLEO-C562RE (STM32C562RE, Cortex-M33). Il suit l'ordre des couches du logiciel : architecture, plateforme cible, pilotes MCAL, services de base, système d'exploitation, configuration, puis vérification.

Le périmètre du Sujet 1 est volontairement limité : trois pilotes MCAL (Mcu, Port, Dio), les services EcuM, SchM et Det, un système d'exploitation minimal et un générateur de configuration. Chaque choix est présenté avec l'alternative écartée et la raison de l'écart.

## 2.1 Architecture logicielle

Le socle reprend la pile en couches d'AUTOSAR Classic : l'application s'appuie sur les services de base (BSW), qui s'appuient sur les pilotes MCAL, eux-mêmes basés sur les API LL de ST et les fonctions CMSIS du cœur.

| Couche | Modules | Rôle |
| --- | --- | --- |
| Application | main, tâches de démonstration | Utilise Dio par canal logique, jamais par registre |
| Services (BSW) | EcuM, Os, Det, SchM | Démarrage, ordonnancement, détection d'erreurs, sections critiques |
| MCAL | Mcu, Port, Dio | Accès matériel via les API LL de ST |
| Fournisseur | STM32CubeC5 (LL, CMSIS) | Fichiers ST copiés sans modification |

La règle de dépendance est stricte : une couche n'appelle que celle du dessous. Un contrôle automatique (`make check-layering`) interdit l'usage de la HAL et des accès directs aux registres en dehors des zones autorisées.

La couche RTE n'est pas implémentée : l'application appelle directement les API des modules. Ce choix réduit le périmètre à ce que le sujet demande ; un RTE minimal reste une évolution possible.

## 2.2 Plateforme cible

La cible est la NUCLEO-C562RE, basée sur un STM32C562RE (Cortex-M33). La LED verte LD1 est sur PA5 et le bouton utilisateur B1 sur PC13.

La chaîne d'horloge par défaut part du HSE, supposé à 24 MHz (à confirmer sur la carte), alimente le PSI, puis PSIS, qui devient SYSCLK à 144 MHz. Une seconde fréquence, 100 MHz, est prévue. Avant l'activation de PSIS, les wait states de la flash sont réglés (4 à 144 MHz) et relus ; après la bascule, la lecture de SWS confirme la source. Au reset, SYSCLK est à 48 MHz.

Tous les accès aux périphériques passent par les API LL de ST (RCC, FLASH, GPIO, bus), choisies plutôt que la HAL pour leur faible épaisseur et leur correspondance directe avec les registres. Les fonctions du cœur (NVIC, SysTick, PRIMASK) restent celles de CMSIS.

## 2.3 Pilotes MCAL

**Mcu.** Mcu\_Init mémorise la configuration et lit la cause du dernier reset. Mcu\_InitClock active le HSE, configure le PSI, règle la flash puis démarre PSIS ; Mcu\_DistributePllClock règle les prédiviseurs à /1 et bascule SYSCLK. Chaque attente d'un indicateur est bornée (MCU\_TIMEOUT\_LOOPS) : un dépassement signale MCU\_E\_TIMEOUT au DET au lieu de bloquer le démarrage. Configurer le PSI alors qu'il tourne déjà donne MCU\_E\_SEQUENCE.

**Port.** Port\_Init active les horloges GPIO, puis pour chaque broche écrit le niveau initial, le type de sortie, la vitesse, le pull et la fonction altérnée, et le mode en dernier : la broche ne change d'état électrique qu'une fois entièrement configurée. Les constantes PORT\_\* sont vérifiées à la compilation contre LL\_GPIO\_\* (\_Static\_assert).

**Dio.** L'application manipule des canaux logiques (DIO\_LED\_GREEN). Dio\_WriteChannel utilise les opérations atomiques de LL ; Dio\_FlipChannel lit puis écrit et est donc protégé par une section critique du SchM. Un canal invalide ou un Dio non initialisé est tracé au DET.

## 2.4 Services de base

**EcuM.** EcuM\_Init configure le Mcu (horloge), le Port, puis rend la main à main(), qui lance StartOS ; EcuM\_StartupTwo, appelée depuis la première tâche, initialise le Dio et passe à l'état RUN. Si une étape échoue, ECUM\_E\_INIT\_FAILED est tracé et l'OS n'est pas démarré. Dans le test d'injection de faute, le journal DET donne la cause (MCU\_E\_TIMEOUT) avant la conséquence.

**SchM.** Une section critique globale et imbriquable : le premier appel sauvegarde PRIMASK et masque les interruptions, la dernière sortie restaure l'état d'origine. Le SchM n'appelle jamais le DET, car le DET utilise lui-même le SchM.

**Det.** Un tampon circulaire de 8 entrées (16 dans la configuration alternative). Quand il est plein, la plus ancienne entrée est écrasée ; le compteur total continue de croître pour signaler la perte. Le hook utilisateur est appelé hors section critique.

## 2.5 Système d'exploitation minimal

L'OS est coopératif, à priorités fixes, et s'inspire des tâches basiques d'AUTOSAR OS : une seule pile, des tâches qui s'exécutent jusqu'à leur fin, une seule activation en attente par tâche (au-delà, E\_OS\_LIMIT). Une tâche a trois états : SUSPENDED, READY, RUNNING.

Le SysTick génère un tick de 1 kHz (500 Hz en configuration alternative). À chaque tick, un compteur 32 bits avance et les alarmes arrivées à échéance, détectées par égalité, activent leurs tâches ; la boucle du noyau lance ensuite la tâche prête la plus prioritaire.

Configuration par défaut : OS\_TASK\_INIT (priorité 3), OS\_TASK\_BSW\_10MS (2, période 10 ticks) et OS\_TASK\_APP\_100MS (1, période 100 ticks). Ce modèle a été retenu parce qu'il est simple à vérifier ; la préemption et les tâches étendues sont hors périmètre.

## 2.6 Configuration et génération de code

L'utilisateur ne modifie qu'un fichier YAML. Le générateur cfggen le valide (schéma JSON puis contrôles croisés : broches, canaux, tâches, alarmes), s'appuie sur un fichier device décrivant les ports et fonctions altérnées du MCU, et produit le code C via des modèles Jinja2 dans Config/Generated.

Les types de configuration sont opaques : l'API publique ne déclare qu'un type incomplet, la structure est définie dans le .c du module et instanciée par le code généré. L'application ne peut donc pas dépendre des champs internes.

Deux configurations valides démontrent qu'aucun pilote n'est modifié :

| Paramètre | config\_default | config\_alt |
| --- | --- | --- |
| SYSCLK | 144 MHz | 100 MHz |
| LED | PA5, push-pull, niveau initial bas | PB0, open-drain, pull-up, niveau initial haut |
| Tick de l'OS | 1 000 Hz | 500 Hz |
| Priorités Init / Bsw / App | 3 / 2 / 1 | 5 / 1 / 4 |
| Alarme Bsw | 10 ticks | 5 ticks |
| Tampon DET | 8 entrées | 16 entrées |

## 2.7 Stratégie de vérification

Les tests s'exécutent sur PC. Les pilotes appellent les vraies fonctions LL de ST, compilées avec le vrai en-tête stm32c5xx.h ; seuls les registres sont remplacés par de la mémoire. Les tests contrôlent donc les valeurs réellement écrites et l'ordre des accès, et injectent des pannes (indicateur jamais prêt, canal invalide).

| Module | Vérifications |
| --- | --- |
| Det | 23 |
| Dio | 57 |
| Port | 27 |
| Mcu | 73 |
| Os | 46 |
| EcuM | 35 |
| **Total** | **261** |

S'y ajoutent 8 tests du générateur et le contrôle de la structure en couches. Ces résultats ne remplacent pas un essai sur la carte, qui n'a pas encore été fait.

## 2.8 Écarts par rapport à AUTOSAR et limites

**Écarts assumés :** pas de RTE ; API de l'OS partielle ; Dio\_Init ajouté pour mémoriser la configuration ; Port\_Init active les horloges GPIO (rôle du Mcu en AUTOSAR) ; configuration en YAML et non en ARXML. Une comparaison détaillée avec la spécification SWS OS R25-11 reste à confirmer, car le PDF n'a pu être lu que partiellement.

**Limites :** rien n'a été exécuté sur la carte ; la fréquence du HSE (24 MHz) est supposée ; seuls 144 et 100 MHz sont gérés ; les tables de broches et de fonctions altérnées sont partielles ; l'OS est coopératif.

## Conclusion

L'étude aboutit à un socle en couches, configuré par YAML, dont les pilotes passent par les API LL de ST et dont le comportement est vérifié sur PC par 261 contrôles. Le chapitre suivant décrit la réalisation et la validation sur la carte NUCLEO-C562RE.
