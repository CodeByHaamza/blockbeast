package fr.blockbeast.ui;

import fr.blockbeast.model.Family;
import javafx.scene.Group;
import javafx.scene.Node;
import javafx.scene.paint.Color;
import javafx.scene.shape.SVGPath;
import javafx.scene.transform.Scale;

/** Les pictogrammes, dessinés sur une grille de 24. */
public enum Icon {
    HOME("M12 3 22 11h-3v10h-5v-6h-4v6H5V11H2z"),
    CARDS("M4 4h10v16H4zM16 5l5 1.5L17.5 20H16z"),
    HAMMER("M3 7h11c0 3 3 4 7 4v3c-4 0-6 1-6 3h2v3H6v-3h3c0-4-6-4-6-10z"),
    SWAP("M7 3 2 8l5 5V10h10V6H7zM17 11l5 5-5 5v-3H7v-4h10z"),
    SWORD("M21 3v4L11.500 16.500l2 2-1.500 1.500-2.700-2.700L6 20.600 3.400 18l3.300-3.300L4 12l1.500-1.500 2 2L17 3z"),
    CHAIN("M12 1.500 21 6.500v11L12 22.500 3 17.500v-11zM12 4 6.500 7 12 10 17.500 7zM5 9v7.300l6 3.300v-7.300zM19 9l-6 3.300v7.300l6-3.300z"),
    SHIELD("M12 2 20 5v6c0 5-3 9-8 11-5-2-8-6-8-11V5z"),
    HEART("M12 21C5 15 2 12 2 8a5 5 0 0 1 10-2 5 5 0 0 1 10 2c0 4-3 7-10 13z"),
    BOLT("M13 2 4 14h6l-1 8 9-12h-6z"),
    PACK("M5 2h14v3l-1 1v14l1 1v1H5v-1l1-1V6L5 5zM12 8l-4 5 4 5 4-5z"),
    TROPHY("M7 3h10v2h4c0 5-2 7-5 7-1 2-2 3-3 3v3h4v3H7v-3h4v-3c-1 0-2-1-3-3-3 0-5-2-5-7h4z"),
    SOUND("M3 9h4l6-5v16l-6-5H3zM16 8c2 2 2 6 0 8M18.500 5c4 4 4 10 0 14"),
    MUTE("M3 9h4l6-5v16l-6-5H3zM16 9l6 6M22 9l-6 6"),
    CLOSE("M5 3l7 7 7-7 2 2-7 7 7 7-2 2-7-7-7 7-2-2 7-7-7-7z"),
    BOT("M11 2h2v3h6v13H5V5h6zM8 9v3h2V9zM14 9v3h2V9zM8 14v2h8v-2zM2 9h2v5H2zM20 9h2v5h-2z"),
    PERSON("M12 3a5 5 0 1 1 0 10 5 5 0 0 1 0-10zM3 21c0-5 4-7 9-7s9 2 9 7z"),
    FANG("M4 3h16l-3 8-5 11-5-11z"),
    HORN("M3 2c1 5 2 8 6 10 4 1 6 0 6-3 0-2-1-3-3-4 6-1 10 3 9 9-1 5-6 8-11 6C4 18 1 10 3 2z"),
    SCALE("M12 1C18 5 21 9 21 14a9 9 0 0 1-18 0c0-5 3-9 9-13z"),
    WING("M22 3C10 2 4 7 4 15l-2 7 6-5h4l1-2h3l1-3h3z");

    private final String path;

    Icon(String path) {
        this.path = path;
    }

    public static Icon of(Family family) {
        return switch (family) {
            case FANGS -> FANG;
            case HORNS -> HORN;
            case SCALES -> SCALE;
            case WINGS -> WING;
        };
    }

    /** Le pictogramme à la taille voulue ; sa couleur vient du style {@code icon} s'il n'en a pas. */
    public Node draw(double size, String color) {
        var shape = new SVGPath();
        shape.setContent(path);
        shape.setFillRule(javafx.scene.shape.FillRule.EVEN_ODD);
        if (color == null) shape.getStyleClass().add("icon");
        else shape.setFill(Color.web(color));
        if (this == SOUND || this == MUTE) {
            shape.setStroke(Color.web(Theme.GOLD));
            shape.setFill(Color.TRANSPARENT);
            shape.setStrokeWidth(2);
        }
        shape.getTransforms().add(new Scale(size / 24, size / 24));
        return new Group(shape);
    }
}
