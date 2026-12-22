package fr.blockbeast.ui;

import javafx.scene.Scene;
import javafx.scene.image.Image;
import javafx.scene.text.Font;

/** Les polices, la feuille de style et les durées communes. */
public final class Theme {
    public static final String GOLD = "#ffc93c";
    public static final String TITLE_FONT = "Lilita One";

    private Theme() {}

    static {
        for (String name : new String[] {"LilitaOne-Regular", "Barlow-Medium", "Barlow-Bold"})
            Font.loadFont(Theme.class.getResourceAsStream("/fr/blockbeast/fonts/" + name + ".ttf"), 14);
    }

    public static void apply(Scene scene) {
        scene.getStylesheets().add(Theme.class.getResource("/fr/blockbeast/theme.css").toExternalForm());
    }

    public static Image appIcon() {
        return Artwork.of("C050");
    }
}
