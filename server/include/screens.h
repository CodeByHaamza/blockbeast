/* Les écrans du jeu en terminal. */
#ifndef BB_SCREENS_H
#define BB_SCREENS_H

#include "link.h"

/* Connexion ou inscription. Faux si le joueur abandonne. */
bool screen_login(Link *link);

/* Le menu principal, jusqu'à ce que le joueur quitte ou que la connexion tombe. */
void screen_home(Link *link);

#endif
