/* BlockBeast en terminal :
 *
 *     blockbeast [hôte] [port] */
#include <stdio.h>
#include <stdlib.h>

#include "link.h"
#include "screens.h"
#include "term.h"

int main(int argc, char **argv)
{
    const char *host = argc > 1 ? argv[1] : "127.0.0.1", *port = argc > 2 ? argv[2] : "8080";
    static Link link;
    if (!link_open(&link, host, port)) {
        fprintf(stderr, "Aucun serveur ne répond sur %s:%s.\n", host, port);
        return EXIT_FAILURE;
    }
    if (!term_start()) {
        fprintf(stderr, "Le jeu a besoin d'un vrai terminal.\n");
        link_close(&link);
        return EXIT_FAILURE;
    }
    if (screen_login(&link)) screen_home(&link);
    term_stop();
    link_close(&link);
    puts("À bientôt sur BlockBeast !");
    return EXIT_SUCCESS;
}
