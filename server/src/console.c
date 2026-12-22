#include "console.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "session.h"

static void print_outcome(cJSON *content)
{
    char *text = cJSON_Print(content);
    puts(text);
    cJSON_free(text);
    cJSON_Delete(content);
}

static void announce(const char *text)
{
    cJSON *message = cJSON_CreateObject(), *content = cJSON_AddObjectToObject(message, "contenu");
    cJSON_AddStringToObject(message, "type", "NOTIFICATION");
    cJSON_AddStringToObject(message, "action", "MESSAGE");
    cJSON_AddStringToObject(content, "de", "Serveur");
    cJSON_AddStringToObject(content, "texte", text);
    cJSON_AddBoolToObject(content, "prive", false);
    session_broadcast(message);
}

static void *console_loop(void *context)
{
    Game *game = context;
    char line[512];
    puts("Commandes : joueurs, verifier, blocs, classement, annonce <texte>, exclure <pseudo>");
    /* Fin de l'entrée = fin de la console, pas une boucle infinie. */
    while (fgets(line, sizeof line, stdin)) {
        line[strcspn(line, "\n")] = '\0';
        if (strcmp(line, "joueurs") == 0) print_outcome(session_list());
        else if (strcmp(line, "verifier") == 0) print_outcome(game_verify_chain(game).content);
        else if (strcmp(line, "blocs") == 0) print_outcome(game_blocks(game, -1, 5).content);
        else if (strcmp(line, "classement") == 0) print_outcome(game_leaderboard(game).content);
        else if (strncmp(line, "annonce ", 8) == 0) announce(line + 8);
        else if (strncmp(line, "exclure ", 8) == 0) puts(session_kick(line + 8) ? "Joueur exclu." : "Joueur inconnu.");
        else if (*line) puts("Commande inconnue.");
    }
    return NULL;
}

void console_start(Game *game)
{
    pthread_t thread;
    if (isatty(STDIN_FILENO) && pthread_create(&thread, NULL, console_loop, game) == 0) pthread_detach(thread);
}
