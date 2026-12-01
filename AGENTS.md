# AGENTS.md

Instructions pour les agents IA (Claude Code, Codex, etc.) qui travaillent sur ce dépôt.

## Contexte

Ce dépôt est un **fork** de [CactusVRStudios/KHARVOX-THIEF](https://github.com/CactusVRStudios/KHARVOX-THIEF), un mod VR OpenXR pour *UNCHARTED: Legacy of Thieves Collection* (voir `README.md`).

- `origin` → mon fork : `https://github.com/phoennx/KHARVOX-THIEF`
- `upstream` → le projet original : `https://github.com/CactusVRStudios/KHARVOX-THIEF`

Si le remote `upstream` n'existe pas encore :

```sh
git remote add upstream https://github.com/CactusVRStudios/KHARVOX-THIEF.git
```

Je compte ajouter et modifier des fonctionnalités dans ce fork, et peut-être proposer certaines d'entre elles au projet original sous forme de Pull Requests. Chaque modification doit donc rester **isolée, propre et proposable seule**.

## Branches

| Branche | Rôle |
| --- | --- |
| `main` | `main` d'upstream + quelques commits propres au fork (ex. `.gitignore` classique). Pas de feature directement dessus. |
| `features/<nom>` | Une branche par modification, créée depuis `main`. |
| `all-features` | Regroupe toutes les branches `features/*`. C'est la branche que je teste sur mon PC. |

### Règles

1. **Une modification = une branche `features/<nom>`**, en kebab-case et descriptive (ex. `features/snap-turn-option`, `features/fix-holster-offset`).
2. Toujours créer une branche feature **depuis `main`**, jamais depuis `all-features` ni depuis une autre feature. Ainsi chaque feature peut devenir une PR indépendante vers upstream.
3. Une fois la feature prête, la **merger dans `all-features`** (merge, pas rebase, pour ne pas réécrire l'historique de `all-features`).
4. Ne jamais merger `all-features` dans une branche feature ni dans `main`.
5. Si une feature dépend d'une autre, le signaler explicitement (dans le message de commit / la description) plutôt que de mélanger les deux dans une même branche.
6. Les PR vers upstream partent d'une branche `features/*` vers `CactusVRStudios/KHARVOX-THIEF:main`. Ne pas ouvrir de PR vers upstream sans ma demande explicite.
7. Ce fichier (`AGENTS.md`) et tout ce qui est propre à mon fork (dont les commits propres au fork sur `main`) ne doivent pas se retrouver dans les PR vers upstream. Avant une PR, rebaser la feature sur `upstream/main` (voir plus bas).

## Workflow type

```sh
# Mettre main à jour depuis upstream
git fetch upstream
git switch main
git merge upstream/main          # main contient des commits propres au fork, pas de fast-forward
git push origin main

# Créer une nouvelle feature
git switch -c features/<nom> main
# ... modifications + commits ...
git push -u origin features/<nom>

# Intégrer la feature dans all-features
git switch all-features            # ou: git switch -c all-features main  (la première fois)
git merge --no-ff features/<nom>
git push origin all-features
```

### Mettre à jour après une évolution d'upstream

```sh
git switch features/<nom>
git rebase main            # ou merge si la branche est déjà partagée / en PR
git switch all-features
git merge main
git merge --no-ff features/<nom>
```

En cas de conflit dans `all-features`, le résoudre dans `all-features` ; si le conflit révèle un vrai problème dans une feature, corriger la branche feature puis la re-merger.

### Préparer une PR vers upstream

`main` contient des commits propres au fork : il faut les retirer de la branche avant la PR, en ne gardant que les commits de la feature.

```sh
git fetch upstream
git switch -c pr/<nom> features/<nom>
git rebase --onto upstream/main main pr/<nom>
git push -u origin pr/<nom>
# PR : phoennx:pr/<nom> → CactusVRStudios/KHARVOX-THIEF:main
```

Attention : upstream utilise un `.gitignore` en liste blanche ; vérifier que les nouveaux fichiers de la feature y sont autorisés (sinon ajouter la règle `!/chemin` dans la PR).

## Conventions

- Messages de commit clairs et en anglais (cohérent avec l'historique upstream), à l'impératif : `Add snap turn option to launcher`.
- Respecter le style de code existant (C++ / CMake, voir `CMakeLists.txt` et `src/`).
- Pas de reformatage massif ni de changements hors sujet dans une branche feature : ça rend les PR upstream difficiles à relire.
- Ne pas committer de binaires, de builds, ni de fichiers du jeu.
- Upstream utilise un `.gitignore` en liste blanche (`*` puis `!/chemin`). Dans ce fork, `main` a un `.gitignore` classique (commit propre au fork, à ne pas envoyer upstream).
- `AGENTS.md` est versionné sur `main` (commit propre au fork, à ne pas envoyer upstream).
- Build : voir la section *Building from source* du `README.md`.
