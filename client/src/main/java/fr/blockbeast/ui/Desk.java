package fr.blockbeast.ui;

import fr.blockbeast.Game;
import fr.blockbeast.net.Api;
import javafx.scene.Node;

/** Ce que la fenêtre principale met à la disposition des pages. */
public interface Desk {
    Api api();

    Game game();

    /** Un message bref, en bas de l'écran. */
    void toast(String text);

    void error(String text);

    /** Affiche une scène plein écran par-dessus la page. */
    void open(Node overlay);

    void closeOverlay();
}
