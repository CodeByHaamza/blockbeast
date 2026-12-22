/* Le protocole vu du côté client : partagé par les bots et le jeu en terminal. */
#ifndef BB_NET_H
#define BB_NET_H

#include <cjson/cJSON.h>

/* Une socket connectée, ou -1. */
int net_connect(const char *host, const char *port);

/* Envoie une demande. `content` est consommé ; NULL pour une action sans
 * paramètre. `id` à 0 : la réponse n'a pas besoin d'être reconnue. */
void net_request(int fd, int id, const char *action, cJSON *content);

/* Lecture sans surprise : 0 ou "" si le champ manque. */
int net_int(const cJSON *object, const char *key);
const char *net_text(const cJSON *object, const char *key);

/* Ce que vaut une carte au combat, au barème de la forge. */
int net_card_value(const cJSON *card);

#endif
