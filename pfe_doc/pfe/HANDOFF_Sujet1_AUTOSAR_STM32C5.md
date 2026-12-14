# HANDOFF — PFE « Socle AUTOSAR-like sur STM32C5 » (Sujet 1, version 0)

Document destiné à un autre assistant (LLM) qui reprend ce travail sans avoir vu la conversation d'origine.
Rédigé le 2026-11-29. Langue de travail de l'utilisateur : **français** (il écrit aussi en anglais ; il répond en français, garder le français sauf demande contraire). Les identifiants de code, commentaires du code et noms d'API sont en anglais.

---

## 0. Comment utiliser ce document

1. Lire les sections 1 à 3 (contexte, objectifs, historique).
2. Récupérer le projet : l'utilisateur doit **fournir `Sujet1_v0_C562RE.zip`** (les fichiers du compte précédent ne sont pas accessibles depuis un autre compte). Sans ce zip, rien ne peut être exécuté ; ce document décrit tout, mais le code est à demander.
3. Décompresser, puis lancer `make test` et `make` pour vérifier l'environnement (section 7) avant toute modification.
4. Lire les sections 8 à 11 avant de toucher au code (décisions de conception, pièges).
5. Les liens d'artefacts (section 4) étaient privés au compte précédent : ne pas compter dessus.

---

## 1. Qui est l'utilisateur et ce qu'il veut

- Étudiant ingénieur (cycle ingénieur, spécialité systèmes embarqués), PFE sur un socle logiciel **AUTOSAR Classic « like »** pour microcontrôleur **STM32**. Il travaille aussi en entreprise sur des drivers STM32 (BSP / Part Drivers), donc connaît bien le bas niveau, STM32CubeIDE et les outils ST.
- Il travaille sous **Windows** (VS Code + extension Cortex-Debug, STM32CubeIDE 1.18.1) ; l'environnement de l'assistant est un conteneur Linux cloud sans accès à la carte.
- Préférences observées : réponses en français, concrètes ; livrables sous forme de fichiers (zip, pptx, docs) ; il veut du code qui compile et des tests, mais aussi des documents pour le rapport PFE.
- Il attend des **fichiers livrés**, pas seulement du code collé dans la conversation.

---

## 2. Contexte PFE (documents sources fournis par l'utilisateur)

Deux documents initiaux (analysés au début de la conversation) :
- `Architecture_MCAL_STM32_AUTOSAR_Final.pptx` : architecture MCAL / BSW AUTOSAR-like sur STM32.
- `Proposition_Sujets_PFE_AUTOSAR_STM32.docx` (version 01/10/2026) : propose 4 sujets de PFE complémentaires.

Découpage des sujets (tel que repris dans les diapositives) :
- **Sujet 1 (celui-ci)** : socle système — EcuM, OS minimal, drivers Mcu / Port / Dio, DET, SchM, générateur de configuration. Démo minimale imposée : une LED pilotée par une tâche OS ; changer broche et priorité **par configuration**, régénérer, sans modifier les drivers.
- **Sujet 2** : services temporels (Gpt, Pwm, Counters, Alarms de l'OS). Il doit pouvoir remplacer les compteurs / alarmes provisoires de l'OS du sujet 1 via un contrat (`docs/Contrat_Os_Sujet2.md`).
- **Sujet 3** : communication (Adc, Can, CanIf).
- **Sujet 4** : supervision (WdgM, WdgIf, Wdg).
- Hors périmètre : SW-C et **RTE complet** (non implémentés).
- Planning proposé sur 6 mois : M1 architecture et contrats, M2 bring-up et EcuM, M3 OS minimal, M4 DIO + DET / SchM, M5 configurateur, M6 intégration et démonstration.

Positionnement à tenir dans le rapport : **« prototype AUTOSAR-like inspiré d'AUTOSAR Classic et OSEK/VDX, sans conformité complète ni certification »**.

---

## 3. Historique de la conversation (ordre chronologique)

1. Analyse détaillée des deux documents sources (en français).
2. Présentation détaillée « état de l'art du sujet 1 » (artefact Slides).
3. Chapitre « Étude de l'art » du rapport PFE (artefact Docs).
4. Demande de commencer le sujet 1 avec un dossier « version 0 ». Première version faite pour une **NUCLEO-L476RG** (dossier `Sujet1_v0`, **abandonné**).
5. Demande des **diagrammes de séquence** du code (3 diagrammes Mermaid, PNG + .mmd). L'utilisateur a aussi écrit « on va utiliser le STM32C5A3CG » à ce moment-là.
6. L'utilisateur précise qu'il travaille avec la **carte NUCLEO-C562RE** (page ST de la carte + dépôt `STMicroelectronics/STM32CubeC5`), **pas** la NUCLEO-L476RG → projet porté sur C562RE (`Sujet1_v0_C562RE`). Le C5A3CG n'est plus utilisé ; la cible retenue est **STM32C562RE**.
7. Question « as-tu créé un OS ? » → réponse : oui, un **noyau coopératif minimal** (pas un OS AUTOSAR/OSEK complet).
8. Demande : **tous les accès registres via les API LL de ST** → conversion de Mcu / Port / Dio en LL ; tests hôte refaits avec le vrai en-tête ST (section 9).
9. Questions de support : comment déboguer le projet (VS Code Cortex-Debug + ST-LINK) ; erreur « ST-LINK: GDB Server Quit Unexpectedly » (section 13) ; comment générer un projet CubeIDE depuis le Makefile / CMake.
10. Questions de conformité : la couche **RTE** n'est pas implémentée ; `EcuM_StartupTwo` est bien dans le standard mais notre EcuM est simplifié (section 12).
11. Adaptation de la présentation « état de l'art » au projet réel (fichier pptx, section 4).
12. Analyse du dépôt **Trampoline RTOS** (section 14).
13. Comparaison de nos APIs OS avec le **SWS OS AUTOSAR R25-11** (section 12).
14. Demande finale : ce document de passation.

---

## 4. Livrables déjà remis à l'utilisateur

| Livrable | Contenu | Remarque |
|---|---|---|
| `Sujet1_v0_C562RE.zip` | Projet complet (firmware, tests, générateur, docs) | Version courante, à jour (README corrigé : 261 vérifications) |
| `Sujet1_Presentation_Projet_C562RE.pptx` | 22 diapositives adaptées au projet | Obtenu en éditant le pptx de l'utilisateur (python-pptx, remplacement de texte par identifiant de forme, mise en forme conservée) |
| Présentation « état de l'art » initiale | Slides artifact (privé) | Générique, antérieure au code |
| Chapitre « Étude de l'art » | Claude Docs (privé) | Pour le rapport PFE |
| `docs/diagrams/01..03` | Séquence : démarrage, exécution cyclique, erreur DET | `.mmd` + `.png` ; **n'illustrent pas encore les appels LL** |
| `Sujet1_v0.zip` (L476RG) | Ancienne version | **Obsolète, ne pas utiliser** |

---

## 5. La cible matérielle

- **Carte** : NUCLEO-C562RE. **MCU** : STM32C562RE, Cortex-M33 avec FPU, 512 Ko de flash, 128 Ko de RAM. Define ST : `STM32C562xx`.
- **LED LD1 = PA5**, **bouton B1 = PC13** (tirés des exemples ST).
- **Chaîne d'horloge** (d'après l'exemple ST `hal/gpio/toggle`) : **HSE 24 MHz (quartz supposé) → PSI → PSIS → SYSCLK = 144 MHz**. Flash : 4 wait states (`LL_FLASH_LATENCY_4WS`), délai de programmation 2 (`LL_FLASH_PROGRAM_DELAY_2`). Seules les fréquences **100 et 144 MHz** sont acceptées par le générateur (160 MHz refusé : wait states non vérifiés). À 100 MHz on garde 4 wait states et `DELAY_1`.
- Registres RCC du C5 utilisés via LL : CR1 (HSEON/HSERDY/PSISON/PSISRDY/PSIKRDY), CR2 (PSIFREQ/PSIREF/PSIREFSRC), CFGR1 (SW/SWS), CFGR2 (prescalers), RSR (flags de reset, RMVF).
- Pas de configuration de tension (PWR), comme dans l'exemple ST.
- Flags compilation ARM : `-mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard`, `-Os -g3`, `-Werror` (sauf les fichiers ST vendorés). Taille du firmware : text ≈ 4,2 Ko, bss ≈ 2,1 Ko.

---

## 6. Architecture du projet

Dossier racine `Sujet1_v0_C562RE/` :

```
App/            main.c, App_Tasks.c (OsTask_Init, OsTask_Bsw10ms, OsTask_App100ms -> Dio_FlipChannel(DIO_LED_GREEN))
Bsw/Common/     Std_Types.h, Platform_Types.h
Bsw/Det/        Development Error Tracer : tampon circulaire (8 par défaut) + hook optionnel
Bsw/SchM/       SchM.c/h, SchM_Port.h : section critique globale imbriquée via PRIMASK
Bsw/EcuM/       EcuM_Init (pré-OS), EcuM_StartupTwo (post-OS), états OFF/STARTUP/RUN/ERROR
Bsw/Os/         Os.c, Os_Alarm.c, Os_Internal.h, Os_Types.h, Os_Port_Stm32.c : noyau COOPÉRATIF minimal
Mcal/Mcu/       Mcu.c, Mcu_Types.h : horloge HSE->PSI->SYSCLK, cause de reset, reset (LL RCC/FLASH)
Mcal/Port/      Port.c : configuration des broches (LL GPIO)
Mcal/Dio/       Dio.c : Read/Write/Flip (LL GPIO)
Tools/cfggen/   cfggen.py (+ schema/config.schema.json, devices/stm32c562re.yaml, templates/*.j2)
Config/yaml/    config_default.yaml, config_alt.yaml, invalid/ (4 configurations invalides)
Config/Generated/  fichiers C/H générés (Det_Cfg.h, Dio_Cfg.h, Dio_PBcfg.c, Mcu_Cfg.h, Mcu_PBcfg.c, Os_Cfg.h, Os_Lcfg.c, Port_Cfg.h, Port_PBcfg.c)
Stm32/          fichiers ST vendorés SANS modification (voir Stm32/VENDORED.md : hashes et licences)
Test/           host/ (6 suites C + stub), cfggen/ (tests Python), config/config_test.yaml
docs/           Contrat_Os_Sujet2.md, diagrams/
Makefile, README.md (en français)
```

### Séquence de démarrage réelle
1. Startup ST (`startup_stm32c562xx.c`) : vecteurs, copie `.data`, zéro `.bss`, `SystemInit`, `main()`.
2. `main()` appelle `EcuM_Init()` puis `StartOS(OSDEFAULTAPPMODE)` ; `StartupHook` active `OsTask_Init`.
3. `EcuM_Init` : `Det_Init` → `Mcu_Init` → `Mcu_InitClock` → attente bornée de `Mcu_GetPllStatus()==MCU_PLL_LOCKED` (`ECUM_PLL_LOCK_TIMEOUT`) → `Mcu_DistributePllClock` → `Port_Init`. En cas d'échec : état `ECUM_STATE_ERROR`, `Port_Init` **non** exécuté, erreur DET `ECUM_E_INIT_FAILED`.
4. `OsTask_Init` appelle `EcuM_StartupTwo` : `Dio_Init`, état `RUN`. Un second appel est rejeté (`ECUM_E_BAD_STATE`).
5. Alarmes autostart générées depuis le YAML : `OsTask_Bsw10ms` toutes les 10 ms, `OsTask_App100ms` toutes les 100 ms (bascule de LD1).

### OS (Bsw/Os) — ce qui existe
- Objets statiques générés : 3 tâches (OS_TASK_INIT prio 3, OS_TASK_BSW_10MS prio 2, OS_TASK_APP_100MS prio 1, **plus grand = plus prioritaire**, égalité → id le plus bas), 2 alarmes, 1 compteur système `OS_COUNTER_SYSTEM` à 1 kHz (SysTick via `SysTick_Config` dans `Os_Port_Stm32.c`).
- Ordonnancement **coopératif** : une tâche s'exécute jusqu'à son retour ; `Os_RunOnce()` choisit la plus prioritaire prête ; idle = WFI. **Pas de pile par tâche** (tout sur la pile principale).
- APIs (Os.h) : `StartOS`, `StartupHook` (fournie par l'application), `ActivateTask`, `TerminateTask` (optionnelle), `GetTaskID`, `GetTaskState`, `SetRelAlarm`, `CancelAlarm`, `GetCounterValue`.
- Une seule activation en attente par tâche (`E_OS_LIMIT` sinon, aussi tracé au DET : « perte d'activation visible »).
- Erreurs : codes retour `E_OS_*` (numérotation OSEK) + rapport DET module 1 avec ids projet 0xA0 à 0xA5.
- **Compteurs et alarmes sont PROVISOIRES** : le sujet 2 les remplacera derrière `docs/Contrat_Os_Sujet2.md`.

### MCAL
- **Mcu** : `Mcu_Init` (config + lecture des flags de reset via `LL_RCC_IsActiveFlag_*`, puis impulsion RMVF), `Mcu_InitClock` (HSE on → attente bornée → refus si PSIS/PSIK déjà prêts (`MCU_E_SEQUENCE`) → `LL_RCC_ConfigPSI` → latence flash + attente + délai de programmation → `LL_RCC_PSIS_Enable`), `Mcu_GetPllStatus` (= PSIS prêt), `Mcu_DistributePllClock` (prescalers /1 puis bascule SYSCLK vers PSIS, attente bornée), `Mcu_GetResetReason`, `Mcu_PerformReset` (`NVIC_SystemReset`), `Mcu_GetSysClockHz`. Les noms « Pll » sont conservés car AUTOSAR les nomme ainsi ; ici ils désignent le **PSI**.
- **Port** : init (horloge GPIO, niveau initial, type de sortie, vitesse, pull, AF 0-7 / 8-15, **mode en dernier**), `Port_SetPinDirection`. `_Static_assert` d'égalité entre constantes `PORT_*` et `LL_GPIO_*`.
- **Dio** : `Dio_Init` (n'existe pas en AUTOSAR, assumé), `Dio_ReadChannel`, `Dio_WriteChannel`, `Dio_FlipChannel` (dans une zone exclusive SchM). Pas de ports ni de groupes en v0.
- Types de configuration **opaques** : les `*_Types.h` ne sont inclus que par le driver et par le `*_PBcfg.c` généré.

---

## 7. Build, tests, outils

| Commande | Effet |
|---|---|
| `make gen` | régénère `Config/Generated` depuis `Config/yaml/config_default.yaml` |
| `make` | firmware → `build/s1_v0.elf/.bin` ; `make CONFIG=Config/yaml/config_alt.yaml` pour la configuration alternative (le Makefile régénère quand `CONFIG` change : stamp `.config_used`) |
| `make test` | `check-layering` + tests hôte C + tests Python du générateur |
| `make flash` | `STM32_Programmer_CLI -c port=SWD -w build/s1_v0.elf -v -rst` |
| `make clean` | nettoie |

Prérequis : `gcc-arm-none-eabi` (testé 13.2.1), `gcc`, `make`, Python 3 avec `pyyaml`, `jinja2`, `jsonschema`.

**Résultats actuels (tous verts)** : tests hôte C = Det 23, Dio 57, Port 27, Mcu 73, Os 46, EcuM 35 → **261 vérifications** ; générateur : **8 tests Python** ; layering OK ; build ARM OK pour la config par défaut (144 MHz) et l'alternative (100 MHz).

`make check-layering` interdit notamment toute référence HAL/registre directe dans les couches non autorisées (ex. un commentaire contenant « HAL_RCC_… » avait fait échouer le contrôle : attention au texte, pas seulement au code).

---

## 8. Décisions de conception importantes

1. **API LL de ST obligatoires** pour tout accès périphérique des drivers MCAL (demande explicite de l'utilisateur). Les fonctions du **cœur** CMSIS (SysTick, `__WFI`, PRIMASK, `NVIC_SystemReset`) restent hors LL (`Os_Port_Stm32.c`, `SchM_Port.h`, `Mcu_PerformReset`).
2. **Pas de HAL.** Les fichiers ST (CMSIS core, en-têtes device, LL, startup, system, linker `stm32c562xe_flash.ld`) sont **vendorés sans modification** ; ils se compilent sans `-Werror` (CFLAGS spécifique au motif `build/Stm32/%.o`).
3. Défines nécessaires : `-DSTM32C562xx -D__INITIAL_SP=__StackTop -D__STACK_LIMIT=__StackLimit` (le startup ST en C utilise `__cmsis_start` et ces symboles).
4. **Configuration statique** : YAML + JSON Schema + description du composant (`devices/stm32c562re.yaml`) + Jinja2 → C/H déterministes. Un test vérifie que `Mcal/` n'est **jamais** modifié par la génération.
5. **Timeouts bornés** sur toute attente de flag « ready », erreur reportée au DET (`MCU_E_TIMEOUT`).
6. **EcuM « Fixed » simplifié** (pas de StartupOne séparée, pas de SLEEP/SHUTDOWN, pas de callouts).
7. **Séparation générique / dépendant de la cible** : `Os_Port_Stm32.c`, `SchM_Port.h`, LL sont les seuls endroits qui connaissent le matériel côté BSW.

---

## 9. Stratégie de test sur PC (ingénieuse, à comprendre avant de modifier)

Objectif : exécuter sur PC **le vrai en-tête ST et les vraies fonctions LL**, avec des périphériques simulés en RAM.

- `Test/host/stub/core_cm33.h` : remplace le `core_cm33.h` de CMSIS (intrinsics `__CLZ`, `__RBIT`, `__LDREXW`/`__STREXW` simulés, `SCB`/`SysTick` minimaux avec masques).
- `Test/host/stub/stm32c5xx.h` : **wrapper** ; fait `#include_next "stm32c5xx.h"` (vrai en-tête ST), puis `#undef GPIOA…/RCC/FLASH` et les redéfinit vers des instances `Stub_GPIOA`, `Stub_RCC`, `Stub_FLASH`… Les LL (inclus après) travaillent alors sur ces variables.
- `Test/host/stub/stm32c5xx_stub.c` : instances, `Stub_ResetAll()`, **modèle matériel de l'horloge** `Stub_RccModelStep()` (les flags READY suivent les bits ON, SWS suit SW), injection de pannes (`Stub_HseStuck`, `Stub_PsiStuck`, `Stub_SwitchStuck`), compteur de resets.
- `Mcu.c` appelle `MCU_SIM_STEP()` seulement sous `UNIT_TEST` (point d'entrée de test, absent du firmware).
- Flags hôte : `-std=gnu11 -Wall -Wextra -Wshadow -Wundef -Werror -DSTM32C562xx -DUNIT_TEST -DMCU_TIMEOUT_LOOPS=1000UL -DECUM_PLL_LOCK_TIMEOUT=1000UL` ; ordre d'include : `-ITest/host/stub` en premier, ST en `-isystem`.

**Pièges déjà rencontrés (ne pas refaire)** :
- `Stm32/Device/Include/stm32c5xx.h` exige `-DSTM32C562xx`, sinon `#error "Please select first the target STM32C5xx device..."`.
- Dans `stm32c5xx_stub.c`, inclure le wrapper avec **`<stm32c5xx.h>`** (chevrons), jamais `"stm32c5xx.h"` : avec des guillemets, le fichier est trouvé dans son propre dossier et `#include_next` retombe sur le wrapper lui-même.
- `GPIOx->IDR` est `const` dans l'en-tête ST : les tests l'écrivent via un cast `(volatile uint32_t *)&GPIOC->IDR`.
- `LL_GPIO_ResetOutputPin` écrit **BRR** (pas BSRR) ; `LL_GPIO_TogglePin` lit ODR puis écrit BSRR ; `LL_AHB2_GRP1_EnableClock` fait un set atomique avec relecture.
- Les macros ST `STM32_ATOMIC_*` utilisent `__LDREXW/__STREXW` (simulés en hôte).

---

## 10. Générateur de configuration (`Tools/cfggen/cfggen.py`)

- Entrée : `--config <yaml>` ; options `--out <dir>`, `--check` (valider sans générer). Sortie : rien n'est écrit en cas d'erreur.
- Validation : schéma JSON (clés inconnues refusées), puis règles sémantiques avec codes : `PIN_UNKNOWN`, `PIN_CONFLICT`, `AF_UNAVAILABLE`, `AF_IGNORED`, `AF_UNVERIFIED` (avertissement), `CLOCK_LIMIT` / `CLOCK_PLL`, `DIO_PIN_UNKNOWN`, `DIO_PIN_MODE`, `DIO_DUPLICATE_PIN`, `DUPLICATE_NAME`, `OS_NO_INIT_TASK`, `ALARM_TASK_UNKNOWN`, `TARGET`, `SCHEMA`, `IO`. Format des messages : `ERROR[CODE]` / `WARNING[CODE]` sur stderr ; code retour 1 pour erreur de validation, 2 pour erreur d'E/S.
- Configuration par défaut : HSE_PSI 144 MHz ; broches LED_GREEN (PA5, sortie push-pull) et BTN_USER (PC13, entrée) ; canaux Dio DIO_LED_GREEN / DIO_BTN_USER ; DET buffer 8 ; OS tick 1000 Hz, 3 tâches, 2 alarmes autostart.
- Configuration alternative : 100 MHz, autres broches, autres priorités (vérifiée : le firmware se rebuild avec).
- Exemples invalides (`Config/yaml/invalid/`) : `pin_conflict`, `clock_too_fast` (160 MHz), `af_unavailable` (PB6 / FDCAN1), `dio_on_alternate_pin` (PB8 / FDCAN1).
- Templates Jinja2 : Mcu_PBcfg.c / Mcu_Cfg.h, Port_PBcfg.c / Port_Cfg.h, Dio_PBcfg.c / Dio_Cfg.h, Det_Cfg.h, Os_Cfg.h / Os_Lcfg.c, `header.j2`. Les tests vérifient les noms LL générés (`LL_RCC_PSIFREQ_144MHZ`, `LL_RCC_PSIREF_24MHZ`, `LL_FLASH_LATENCY_4WS`, `LL_FLASH_PROGRAM_DELAY_2` / `_1`, `LL_AHB2_GRP1_PERIPH_GPIOA`).

---

## 11. Limites connues et hypothèses à vérifier (honnêteté nécessaire)

1. **Rien n'a été exécuté sur la carte.** Tout est validé à la compilation et sur PC.
2. **Quartz HSE 24 MHz supposé** (comme dans l'exemple ST). À confirmer sur le schéma de la NUCLEO-C562RE ; sinon `MCU_E_TIMEOUT`, état `ECUM_ERROR`, LED inerte.
3. Fréquences acceptées : 100 et 144 MHz seulement.
4. Table des **broches** par boîtier reprise du schéma L4, non vérifiée pour le C562RE 64 broches ; table des **fonctions alternées très partielle** (I2C1 PB6/PB7, FDCAN1 PB8/PB9) ; autres AF via `af:` numérique avec avertissement.
5. `SchM` : verrou global PRIMASK, jamais éprouvé sous interruption réelle.
6. OS : pas de préemption, d'événements, de ressources, d'ISR catégorie 2, de pile par tâche.
7. Valeurs « ID » diagrammes : les diagrammes de séquence ne montrent pas encore les appels LL.

---

## 12. Conformité AUTOSAR (réponses déjà données à l'utilisateur)

- **RTE : non implémentée** (ni SWC, ni ports, ni runnables, ni `Rte_*.c`). SchM ≠ RTE (SchM = sections exclusives ; le BSW Scheduler AUTOSAR ordonnance les MainFunctions via RTE). Une RTE minimale demanderait : modèle YAML de SWC/runnables/ports, générateur `Rte.c`/`Rte_<SWC>.h`, mapping runnables→tâches, `Rte_Read/Rte_Write/Rte_Call`. Proposée à l'utilisateur, non faite.
- **`EcuM_StartupTwo`** existe dans le standard (appelée depuis une tâche OS après `StartOS`) ; chez nous `EcuM_Init` regroupe StartupOne et la préparation, et `StartOS` est appelé par `main`. À présenter comme « EcuM Fixed simplifié inspiré de la spécification ».
- **APIs de l'OS vs SWS OS R25-11** (`AUTOSAR_CP_SWS_OS.pdf`) — l'analyse n'a pu lire que des extraits du PDF (≈ 700 000 caractères) ; les tableaux détaillés d'`ActivateTask`, `TerminateTask`, `GetTaskState`, `CancelAlarm` n'ont **pas** pu être lus et sont jugés d'après OSEK (ISO 17356-3), à relire au chapitre 8 du SWS. Le fichier `RS_OS.pdf` n'a pas été lu.
  - Conforme : `SetRelAlarm` avec incrément 0 → `E_OS_VALUE` (SWS_Os_00304) ; `E_OS_ID` pour objet invalide ; `GetCounterValue` ; `TerminateTask` hors tâche → `E_OS_CALLEVEL` ; numérotation OSEK des `E_OS_*`.
  - **Écarts** : (1) `TerminateTask` facultatif, alors que le SWS exige `E_OS_MISSINGEND` + ErrorHook si une tâche finit sans `TerminateTask/ChainTask` (SWS_Os_00052/00069) ; (2) pointeur NULL → SWS demande `E_OS_ILLEGAL_ADDRESS` (SWS_Os_00566), nous renvoyons `E_OS_VALUE` ; (3) identifiants de service propres au projet (0x01-0x07) alors que le SWS donne par ex. `IncrementCounter`=0x0F, `GetCounterValue`=0x10 ; (4) erreurs signalées au DET au lieu de l'ErrorHook ; (5) états de tâche nommés `OS_TASKSTATE_*`, pas de `WAITING` ; (6) alarmes : action `ActivateTask` seulement ; `IncrementCounter` non public.
  - **APIs absentes** : `ChainTask`, `Schedule`, `SetAbsAlarm`, `GetAlarm`, `GetAlarmBase`, `IncrementCounter`, `GetElapsedValue`, `ShutdownOS`, `GetActiveApplicationMode`, `Disable/Enable/Suspend/ResumeAllInterrupts`, ErrorHook/ShutdownHook/PreTaskHook/PostTaskHook, événements, ressources, ISR cat. 2, protection mémoire/temporelle, schedule tables, multi-cœur.
  - Corrections peu coûteuses proposées (non faites) : `E_OS_MISSINGEND` + ErrorHook, `E_OS_ILLEGAL_ADDRESS`, alignement des ids de service, `ChainTask`/`GetAlarm`/`GetAlarmBase`/`IncrementCounter`/`ShutdownOS`, renommage des états.

---

## 13. Débogage sur carte (problème en cours côté utilisateur)

- Outils de l'utilisateur : VS Code + Cortex-Debug 1.12.1, ST-LINK GDB server `2.2.100.202501151542` et CubeProgrammer `2.2.100.202412061334` (fournis par **STM32CubeIDE 1.18.1**), `arm-none-eabi-gdb.exe`.
- Symptôme : `ST-LINK: GDB Server Quit Unexpectedly` au lancement (commande serveur : `-p 50000 -cp <cubeprogrammer>/tools/bin --swd --halt`).
- Hypothèse principale (non confirmée, car le journal de l'onglet TERMINAL (gdb-server) n'a pas été fourni) : ces versions d'outils sont trop anciennes pour la famille **STM32C5** (très récente) → mettre à jour STM32CubeProgrammer / CubeIDE / CubeCLT. Autres causes : firmware ST-LINK de la carte à mettre à jour (CubeProgrammer → onglet ST-LINK → Firmware upgrade), port 50000 occupé, session de debug concurrente, câble USB sans données.
- Étapes de diagnostic données : `STM32_Programmer_CLI.exe -c port=SWD mode=UR`, lancer `ST-LINK_gdbserver.exe` à la main avec `-e`/`--verbose` pour voir l'erreur, `showDevDebugOutput: "raw"` dans `launch.json`.
- Exemple `launch.json` donné : `servertype: stlink`, `executable: build/s1_v0.elf`, `device: STM32C562RE`, `interface: swd`, `runToEntryPoint: main`, plus un `svdFile` (fichier SVD à fournir par CubeIDE / pack ST). Le firmware est compilé `-Os -g3` : le pas à pas peut sauter des lignes.
- Points d'arrêt utiles : `Det_ReportError`, `Mcu_InitClock`, `EcuM_Init`, `HardFault_Handler` (boucle infinie dans le startup ST). Option : débogage **sur PC** avec `gdb build/test_mcu` (les tests hôte sont compilés avec `-g`).
- Import CubeIDE : « Makefile Project with Existing Code » (commande `make`, toolchain MCU ARM GCC). CubeIDE ne génère pas un projet depuis un Makefile ; il n'y a **pas de `CMakeLists.txt`** (proposé, non fait).

---

## 14. Analyse du dépôt Trampoline RTOS (référence d'OS)

Dépôt `TrampolineRTOS/trampoline` (CNRS / Univ. Nantes / Centrale Nantes), cloné et lu (commit du 2026-10-19), **non compilé**.
- RTOS statique aligné **OSEK/VDX OS et AUTOSAR OS 4.2** (SC1 à SC4), préemptif, priorité fixe, tas de prêts (clé = priorité + rang d'activation), **pile par tâche** et pile noyau, appels système par SVC sur Cortex-M ; ports Cortex-M/A/R, RISC-V, PPC, AVR, MSP430, RH850, POSIX ; **STM32F407, F303, L432** (pas de C5).
- Configuration en **OIL** compilée par **GOIL** (GALGAS + templates GTL) → C, scripts de lien, CMake/VSCode. Dossiers : `os/` (noyau OSEK, ~4 800 lignes), `autosar/` (extensions AUTOSAR OS), `com/` (OSEK COM), `machines/` (ports), `goil/`, `examples/`, `tests/`.
- **Licence GPLv2** (en-tête dans chaque fichier) : intégrer leur code impose la GPLv2 pour le dérivé ; à discuter avec l'encadrant.
- Pistes proposées : (1) garder notre OS minimal et citer Trampoline comme référence ; (2) passer notre OS en préemptif (PendSV, pile par tâche) en s'inspirant de l'architecture sans copier ; (3) utiliser Trampoline tel quel (port M33 à écrire, adaptateur YAML→OIL). Aucun choix n'a été fait.

---

## 15. Prochaines étapes suggérées

1. **Valider sur la carte** : confirmer le quartz HSE 24 MHz, vérifier SYSCLK = 144 MHz et que LD1 (PA5) bascule toutes les 100 ms. Résoudre le problème de GDB server (mise à jour des outils ST).
2. Vérifier la table des broches / AF du C562RE (boîtier 64 broches) contre le datasheet.
3. Décider du niveau de conformité OS visé : appliquer les corrections SWS peu coûteuses (section 12) et/ou passer en préemptif.
4. Éventuellement : RTE minimale (générateur), `CMakeLists.txt`, projet CubeIDE importable.
5. Mettre à jour les diagrammes de séquence pour montrer les appels LL.
6. Rapport PFE : réutiliser la section « conformité et écarts » (section 12) et le tableau « Trampoline vs notre OS » ; la présentation `Sujet1_Presentation_Projet_C562RE.pptx` est cohérente avec l'état actuel du code.
7. Préparer l'intégration avec le **Sujet 2** via `docs/Contrat_Os_Sujet2.md`.

---

## 16. Conseils pratiques pour l'assistant qui reprend

- Commencer par `make test` pour s'assurer que tout est vert (261 + 8 + layering) avant de changer quoi que ce soit ; relancer après chaque modification, et refaire `make` (ARM) pour la config par défaut et `CONFIG=Config/yaml/config_alt.yaml`.
- Ne jamais modifier les fichiers sous `Stm32/` ; toute adaptation passe par le stub de test ou les drivers MCAL.
- Ne pas présenter le projet comme conforme AUTOSAR : toujours « AUTOSAR-like, sous-ensemble, écarts documentés ».
- Ne pas affirmer qu'un comportement matériel est validé : rien n'a tourné sur la carte.
- Signaler les incertitudes explicitement (quartz, wait states, AF, outils de debug) ; l'utilisateur apprécie la franchise sur ce qui n'est pas vérifié.
- Livrer les résultats sous forme de fichiers (zip, pptx, md) et résumer en français en quelques lignes.
- Pour éditer le pptx : unpack/python-pptx, remplacer le texte paragraphe par paragraphe en conservant le premier `rPr`, vérifier avec `validate.py` et un rendu image (LibreOffice → PDF → images) ; attention aux identifiants de forme (le titre d'une carte et son texte sont deux formes distinctes).
