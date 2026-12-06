# Serveur distant (MariaDB / MySQL) pour qTLF

*English version: [REMOTE-SERVER.md](REMOTE-SERVER.md)*

Le serveur distant de qTLF (*Configuration › Réseau… › Remote server*) conserve et partage les QSO
de tous les postes. Le log de chaque PC reste sa propre base SQLite : la saisie n'attend jamais le
serveur. qTLF a seulement besoin **d'une base et d'un utilisateur** ; il crée ses tables lui-même
(`qtlf_qso`, `qtlf_rev`).

Sommaire :
1. [NAS Synology (DSM 7)](#1-nas-synology-dsm-7)
2. [MariaDB sur un PC Linux / Raspberry Pi](#2-mariadb-sur-un-pc-linux--raspberry-pi)
3. [Réglages de qTLF](#3-réglages-de-qtlf)
4. [En cas de problème](#4-en-cas-de-problème)
5. [Sécurité](#5-sécurité)
6. [Fonctionnement : les postes et le serveur](#6-fonctionnement--les-postes-et-le-serveur)
7. [Heure des PC (NTP)](#7-heure-des-pc-ntp)

---

## 1. NAS Synology (DSM 7)

> **Port** : sur un Synology, MariaDB 10 écoute en général sur le port **3307** (3306 était celui
> de MariaDB 5). Utilisez le port affiché dans l'application MariaDB 10.

### 1.1 Installer MariaDB 10
1. **Centre de paquets** › chercher **MariaDB 10** › *Installer*.
2. Pendant l'installation, DSM demande un **mot de passe root pour MariaDB**. Notez-le : il sert à
   créer la base (ce n'est pas le mot de passe de votre compte DSM).

### 1.2 Autoriser les connexions réseau (indispensable)
Par défaut, MariaDB 10 refuse souvent les connexions venant des autres PC.
1. Ouvrir l'application **MariaDB 10** (menu principal de DSM, ou Centre de paquets › Ouvrir).
2. Cocher **Activer la connexion TCP/IP** (*Enable TCP/IP connection*).
3. **Noter le port** affiché (en général **3307**).
4. *Appliquer*.

### 1.3 Créer la base et l'utilisateur (phpMyAdmin, sans ligne de commande)
1. **Centre de paquets** › chercher **phpMyAdmin** › *Installer* (DSM installe Web Station, PHP…
   si nécessaire).
2. Ouvrir **phpMyAdmin**, se connecter en **root** avec le mot de passe root de MariaDB (1.1).
3. **Base** : onglet *Bases de données* › nom `qtlf`, interclassement `utf8mb4_general_ci` › *Créer*.
4. **Utilisateur** : onglet *Comptes d'utilisateurs* › *Ajouter un compte d'utilisateur* :
   * Nom d'utilisateur : `qtlf`
   * Nom d'hôte : `192.168.1.%` — les trois premiers nombres de l'adresse de vos PC suivis de `%` :
     seuls les PC de votre réseau local peuvent se connecter.
   * Mot de passe : un mot de passe qui ne sert nulle part ailleurs.
   * Ne **pas** cocher *Privilèges globaux*. *Exécuter*.
5. **Droits sur la base qtlf seulement** : compte `qtlf` › *Modifier les privilèges* › *Base de
   données* › choisir `qtlf` › *Exécuter* › *Tout cocher* › *Exécuter*.

Ou tout d'un coup dans l'onglet **SQL** de phpMyAdmin :
```sql
CREATE DATABASE qtlf CHARACTER SET utf8mb4;
CREATE USER 'qtlf'@'192.168.1.%' IDENTIFIED BY 'votre_mot_de_passe';
GRANT ALL ON qtlf.* TO 'qtlf'@'192.168.1.%';
```

### 1.4 Pare-feu du Synology (s'il est activé)
**Panneau de configuration › Sécurité › Pare-feu** › *Modifier les règles* : autoriser le port de
MariaDB (**3307**, ou celui de 1.2), en TCP, **depuis votre sous-réseau local seulement**
(par ex. 192.168.1.0 / 255.255.255.0).

**Ne jamais rediriger ce port sur la box Internet.** Pour un PC hors de chez vous, utiliser un VPN
(paquet Synology *VPN Server*, Tailscale…).

### 1.5 Sauvegarde
**Hyper Backup** › créer une tâche de sauvegarde de données et choisir **MariaDB 10** parmi les
applications.

---

## 2. MariaDB sur un PC Linux / Raspberry Pi

```sh
sudo apt install mariadb-server          # Debian / Ubuntu / Raspberry Pi OS
sudo mysql                               # en root, pas de mot de passe avec sudo
```
```sql
CREATE DATABASE qtlf CHARACTER SET utf8mb4;
CREATE USER 'qtlf'@'192.168.1.%' IDENTIFIED BY 'votre_mot_de_passe';
GRANT ALL ON qtlf.* TO 'qtlf'@'192.168.1.%';
```
Par défaut, MariaDB n'écoute que sur le PC lui-même (127.0.0.1). Pour accepter les autres PC, dans
`/etc/mysql/mariadb.conf.d/50-server.cnf` mettre `bind-address = 0.0.0.0`, puis
`sudo systemctl restart mariadb`. Le port est **3306**. Pare-feu (si `ufw` est utilisé) :
`sudo ufw allow from 192.168.1.0/24 to any port 3306 proto tcp`.

---

## 3. Réglages de qTLF

Sur **chaque PC** : **Configuration › Réseau… › Remote server** :

| Champ | Valeur |
|---|---|
| Share the QSOs through this server | coché |
| Server | adresse IP du NAS / PC, par ex. `192.168.1.10` |
| Port | **3307** sur un Synology (celui affiché dans MariaDB 10), **3306** sous Linux |
| Database | `qtlf` |
| User | `qtlf` |
| Password | le mot de passe de l'utilisateur `qtlf` |

**Test connection** doit répondre *Connexion OK (tables prêtes)*. Puis *OK* : la barre d'état
affiche *Serveur 192.168.1.10 : OK* (vert). Tous les postes doivent ouvrir **le même concours**
(mêmes règles, date et indicatif).

Le PC doit avoir le pilote MariaDB de Qt : Linux `libqt6sql6-mysql` (installé par
`build-linux.sh --deps`), Windows `sqldrivers\qsqlmysql.dll` + `libmariadb.dll` à côté de
`qtlf.exe` (voir [BUILD-WINDOWS.md](BUILD-WINDOWS.md) §6).

---

## 4. En cas de problème

| Message de qTLF | Cause probable |
|---|---|
| *Can't connect to server… (111)*, ou délai dépassé | TCP/IP non activé (1.2), mauvais port (3306 au lieu de 3307), pare-feu (1.4), mauvaise adresse |
| *Access denied for user 'qtlf'@'192.168.1.23'* | mauvais mot de passe, ou le nom d'hôte de l'utilisateur ne couvre pas l'adresse de ce PC (1.3) |
| *Unknown database 'qtlf'* | base non créée, ou autre nom dans qTLF |
| *Le pilote MariaDB / MySQL de Qt manque* | pilote absent sur ce PC (section 3) |
| *TLS/SSL error: SSL is required, but the server does not support it* | MariaDB Connector/C ≥ 3.4 impose TLS par défaut ; qTLF ≥ 0.13.3 définit lui-même `MARIADB_TLS_DISABLE_PEER_VERIFICATION=1`. Avec un qTLF plus ancien : mettre cette variable d'environnement à 1 |
| *Serveur … : injoignable* (rouge) pendant le concours | NAS en veille / redémarrage, réseau coupé : qTLF continue de logguer et réessaie toutes les 15 s ; les QSO manquants s'échangent au retour du serveur |

Pour vérifier depuis un PC Linux : `mariadb -h 192.168.1.10 -P 3307 -u qtlf -p qtlf`.

---

## 5. Sécurité

Le mot de passe est enregistré **en clair** dans `qTLF.ini`. Donc :
* un utilisateur (`qtlf`) avec des droits **sur la base qtlf seulement**, jamais `root` ;
* autorisé **depuis le réseau local seulement** (`'qtlf'@'192.168.1.%'`) ;
* un mot de passe qui ne sert nulle part ailleurs ;
* le port de MariaDB **jamais ouvert sur Internet** (VPN pour un PC éloigné).

---

## 6. Fonctionnement : les postes et le serveur

### 6.1 Pas de chef d'orchestre
**Aucun poste ne synchronise pour les autres, et le serveur ne fait rien de lui-même.** Le serveur
MariaDB est un **cahier partagé passif** : deux tables, aucun programme qTLF ne tourne sur le NAS.
**Chaque qTLF se synchronise lui-même** avec le serveur : il y écrit ses propres changements et y
lit ceux des autres.

```
        Poste A (RUN)                           Poste B (MULT)
   ┌─────────────────────┐   UDP (immédiat)   ┌─────────────────────┐
   │ SQLite locale (log) │◄──────────────────►│ SQLite locale (log) │
   └──────────┬──────────┘                    └──────────┬──────────┘
     écrit ses changements                      écrit ses changements
     lit ceux des autres (5 s)                  lit ceux des autres (5 s)
              │                                          │
              └──────────►  Serveur MariaDB   ◄──────────┘
                            (qtlf_qso, qtlf_rev)
```

La base SQLite locale de chaque PC reste **le log de ce PC** : la saisie n'attend jamais le réseau
ni le serveur (le serveur est interrogé dans un fil d'exécution séparé, avec des délais courts).

### 6.2 Les tables du serveur
* **`qtlf_qso`** : **une ligne par QSO** (ou par suppression), mise à jour sur place : uuid, clé du
  concours (règles + date + indicatif), numéro de **révision**, heure de la dernière modification,
  marque de suppression, nom du poste, le QSO complet (JSON). Un serveur peut contenir plusieurs
  concours : chaque poste ne lit que le concours qu'il a ouvert.
* **`qtlf_rev`** : un compteur. Chaque écriture prend le numéro suivant (1, 2, 3…) pour sa ligne.
  Pour savoir ce qui a changé, un poste demande « toutes les lignes dont la révision dépasse la
  dernière que j'ai vue ».

### 6.3 Les trois règles de fusion
1. **Chaque QSO a un identifiant unique** (uuid), créé par le poste qui le loggue : le même QSO a le
   même identifiant sur A, sur B et sur le serveur.
2. **Chaque QSO porte l'heure de sa dernière modification** (`updated`, à la milliseconde). Quand
   deux versions du même QSO se rencontrent, **la plus récente gagne** — sur chaque poste et sur le
   serveur ; une version plus ancienne ou identique est ignorée. D'où l'importance d'horloges justes
   (section 7). (Deux modifications du même QSO à la même milliseconde exactement sont pratiquement
   impossibles ; le serveur et les postes pourraient alors garder des versions différentes jusqu'à
   la modification suivante.)
3. **Une suppression est gardée en mémoire** (« pierre tombale ») : sur chaque poste
   (`qso_deleted`) et sur le serveur (ligne avec `deleted = 1`). Sinon, un poste qui a encore le QSO
   le renverrait et il ressusciterait.

### 6.4 Ce que fait chaque poste, et quand

| Moment | Vers le serveur |
|---|---|
| QSO **loggué / corrigé / supprimé sur ce poste** | **envoi immédiat** (ce changement seulement) |
| **toutes les 5 s** | **lecture** des changements depuis la dernière révision vue → appliqués au log local |
| **à la connexion** (démarrage, ouverture du concours, retour du serveur) | **comparaison complète** : envoi de tout ce que le serveur n'a pas ou a en plus ancien, puis lecture de **tout** le concours |
| **toutes les minutes** | même comparaison, en ne relisant que les nouveautés |
| **serveur injoignable** | statut rouge, **nouvel essai toutes les 15 s** ; la saisie continue |

**L'écriture d'un changement** est une transaction : le serveur regarde s'il a déjà ce QSO dans une
version aussi récente ou plus récente — alors rien n'est écrit ; sinon, le changement prend la
révision suivante et est enregistré. Le compteur reste verrouillé jusqu'à la fin de l'écriture : les
révisions sont écrites dans l'ordre, et un poste qui lit n'en saute jamais une.

En parallèle sur le réseau local (UDP) : QSO envoyés aussitôt ; toutes les 10 s, chaque poste
annonce sa fréquence et une empreinte de son log ; deux postes dont les empreintes diffèrent
s'échangent leurs logs (au plus une fois par 30 s).

### 6.5 Les scénarios
1. **A loggue un QSO** (réseau et serveur en marche) : A l'écrit dans sa SQLite (instantané) → l'envoie
   en **UDP à B** (B l'a en moins d'une seconde) → l'envoie **au serveur** (révision 42 par exemple).
   Dans les 5 s, B lit le serveur, le trouve, l'a déjà dans la même version : **ignoré**. B ne le
   renvoie pas (un poste n'envoie immédiatement que **ses propres** changements).
2. **Correction / suppression** : même chemin, avec une heure plus récente ou la marque de
   suppression.
3. **Le serveur s'arrête pendant le concours** (NAS en veille, redémarrage) : A et B continuent de
   logguer et de s'échanger les QSO en UDP ; leurs écritures au serveur échouent (statut rouge). Au
   retour du serveur (≤ 15 s), chaque poste fait une comparaison complète et envoie ce qui manque. Si
   A et B envoient le même QSO, le serveur garde le premier et ignore le second (identique) : jamais
   de doublon.
4. **Le réseau local est coupé, le serveur répond** : les QSO passent **par le serveur**, avec 5 s de
   délai au plus. **Le chat, les fréquences et la réservation des numéros de série ne passent pas** :
   ils n'existent qu'en UDP.
5. **B démarre en retard** (ou était éteint) : à l'ouverture du concours, B lit **tout** le concours
   sur le serveur et envoie ce que lui seul aurait ; en même temps, A et B voient par UDP que leurs
   logs diffèrent et se les échangent. Les deux voies apportent les mêmes QSO : doublons ignorés.
6. **Un poste sans le serveur** (A n'a pas de serveur configuré, B oui) : A envoie ses QSO à B en UDP ;
   à sa comparaison de chaque minute, B voit que le serveur ne les a pas et **les y envoie
   lui-même**. Le serveur a tout dès qu'**au moins un** poste y accède.
7. **Un PC éloigné, par VPN, serveur seulement** : il reçoit les QSO des autres avec 5 s de délai au
   plus, et les autres reçoivent les siens avec le même délai ; ni chat ni fréquences. **Numéros de
   série** : le prochain numéro vient du plus grand numéro du log, donc pendant ces 5 s deux postes
   pourraient donner le même numéro (sur le réseau local, la réservation par UDP l'évite).
8. **Deux opérateurs corrigent le même QSO presque en même temps** : les deux versions partent au
   serveur, qui garde **la plus récente** ; chaque poste la relit et l'adopte — en quelques secondes,
   tout le monde a la même. Avec des horloges décalées, c'est le décalage qui décide : d'où NTP.

### 6.6 Ce qui n'est pas sur le serveur
* le chat, les fréquences, la liste des postes, les numéros de série réservés (réseau local
  seulement) ;
* les messages CW, le manipulateur, la configuration (chaque PC garde les siens) ;
* la base locale de chaque PC reste **la référence** pour ce PC : le serveur en est une copie
  partagée.

### 6.7 Limites actuelles
* Les suppressions ne sont jamais purgées (serveur et postes) : quelques lignes, sans conséquence.
* La lecture se fait par paquets de 5000 changements au plus : un très gros concours se rattrape en
  plusieurs passages (5 s chacun).
* Pas d'historique : le serveur garde la dernière version de chaque QSO, pas la liste de ses
  modifications.

---

## 7. Heure des PC (NTP)

Tous les PC (et le NAS) doivent avoir **la même heure, à une seconde près**, et si possible l'heure
UTC exacte. La règle de fusion s'en sert (6.3), et le log aussi (heure de chaque QSO, périodes du
concours).

### 7.1 Le plus simple : le Synology comme horloge de la station
Tous les PC prennent l'heure sur le NAS, qui la prend sur Internet. Même si Internet tombe pendant
le concours, tous les postes restent d'accord entre eux — c'est ce dont la synchronisation a besoin.

**Sur le Synology (DSM 7)**
1. *Panneau de configuration › Options régionales › Heure* : **Synchroniser avec un serveur NTP**
   (par ex. `pool.ntp.org`).
2. Onglet **Service NTP** : cocher **Activer le service NTP** — le NAS devient le serveur de temps du
   réseau local.
3. Pare-feu du Synology (s'il est activé) : autoriser le **port UDP 123** depuis le réseau local.

**Sur chaque PC Windows** (invite de commandes **en administrateur** ; adapter l'adresse du NAS) :
```bat
w32tm /config /manualpeerlist:"192.168.1.10,0x9" /syncfromflags:manual /reliable:no /update
net stop w32time && net start w32time
w32tm /resync
w32tm /query /status
```
* Hors domaine d'entreprise, Windows ne resynchronise par défaut qu'**une fois par semaine** :
  l'horloge peut dériver de plusieurs secondes. Toutes les heures : valeur de Registre
  `SpecialPollInterval` (DWORD) = `3600` dans
  `HKLM\SYSTEM\CurrentControlSet\Services\W32Time\TimeProviders\NtpClient`, puis relancer le
  service.
* Écart avec le NAS (doit rester sous ±0,1 s) :
  `w32tm /stripchart /computer:192.168.1.10 /samples:5 /dataonly`

**Sur chaque PC Linux / Raspberry Pi**
* Vérifier : `timedatectl` → *System clock synchronized: yes*, *NTP service: active*.
* **systemd-timesyncd** (Debian, Ubuntu, Raspberry Pi OS) : `NTP=192.168.1.10` dans
  `/etc/systemd/timesyncd.conf`, puis
  `sudo systemctl restart systemd-timesyncd && timedatectl timesync-status`.
* **chrony** : `server 192.168.1.10 iburst` dans `/etc/chrony/chrony.conf`, puis
  `sudo systemctl restart chrony && chronyc tracking`.
* **Raspberry Pi** : pas d'horloge sauvegardée ; démarré sans réseau, il a une heure fausse.
  Attendre que `timedatectl` indique *synchronized: yes* avant d'ouvrir qTLF.

### 7.2 Un PC sans Internet
* **Sur le réseau local, sans Internet** : aucun problème — NTP a besoin d'un serveur de temps sur le
  réseau local, pas d'Internet. Faire pointer le PC vers le NAS (7.1). Une **seule** machine de la
  station a besoin de l'heure exacte : le NAS s'il a Internet, sinon n'importe quel PC avec Internet
  ou un GPS qui sert l'heure aux autres (Linux chrony : `allow 192.168.1.0/24` et
  `local stratum 10`).
* **Relié à rien** (ni réseau local, ni Internet) : il ne peut pas être synchronisé avec les autres —
  mais qTLF ne partage rien avec lui non plus (ni UDP, ni serveur). Il lui faut seulement **l'heure
  UTC exacte pour son log** :
  * **récepteur GPS USB** : l'UTC à la seconde, partout. Windows : un utilitaire qui règle l'horloge
    depuis le GPS (par ex. *NMEATime2*, ou *Meinberg NTP* configuré pour un GPS) ; Linux : `gpsd` +
    `chrony` (`refclock SHM 0`) ;
  * **récepteur DCF77** (signal horaire allemand, reçu dans presque toute l'Europe) : clés USB avec
    leur logiciel ;
  * **à la main** juste avant le concours, d'après une référence fiable (l'heure d'un téléphone,
    donnée par le réseau mobile) : suffisant pour un log juste à la minute ; revérifier pendant un
    long concours (l'horloge d'un PC peut dériver de plusieurs secondes par jour).
* **Toute la station sans Internet** (portable, Field Day) : un **GPS sur un PC (ou un Raspberry
  Pi)** qui sert l'heure aux autres par le réseau local : UTC exacte et postes d'accord entre eux.

### 7.3 Précision nécessaire
* **Synchronisation qTLF** : une seconde suffit largement — l'heure ne départage deux versions d'un
  même QSO que si deux postes le corrigent presque en même temps, ce qui est rare.
* **Log et Cabrillo** : l'heure de chaque QSO doit être juste à la minute ; les organisateurs croisent
  les logs, et des minutes d'écart peuvent faire perdre des QSO.
