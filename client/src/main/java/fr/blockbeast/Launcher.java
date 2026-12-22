package fr.blockbeast;

import javafx.application.Application;

/** Point d'entrée : Java refuse de démarrer un jar dont la classe principale étend Application. */
public final class Launcher {
    private Launcher() {}

    public static void main(String[] args) {
        Application.launch(App.class, args);
    }
}
