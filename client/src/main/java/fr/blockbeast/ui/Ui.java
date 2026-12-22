package fr.blockbeast.ui;

import fr.blockbeast.net.ServerException;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.function.Consumer;
import javafx.application.Platform;
import javafx.geometry.Pos;
import javafx.scene.Node;
import javafx.scene.control.Button;
import javafx.scene.control.Label;
import javafx.scene.control.ScrollPane;
import javafx.scene.layout.HBox;
import javafx.scene.layout.Priority;
import javafx.scene.layout.Region;
import javafx.scene.layout.VBox;

/** Les petites briques d'interface, écrites une seule fois. */
public final class Ui {
    private Ui() {}

    /** Attend une réponse puis revient sur le thread de JavaFX, en succès ou en échec. */
    public static <T> void when(CompletableFuture<T> answer, Consumer<T> success, Consumer<String> failure) {
        answer.whenCompleteAsync((value, error) -> {
            if (error == null) success.accept(value);
            else failure.accept(explain(error));
        }, Platform::runLater);
    }

    static String explain(Throwable error) {
        Throwable cause = error instanceof CompletionException && error.getCause() != null ? error.getCause() : error;
        return cause instanceof ServerException ? cause.getMessage() : "Le serveur met trop de temps à répondre.";
    }

    public static Label label(String text, String... styles) {
        var label = new Label(text);
        label.getStyleClass().addAll(styles);
        return label;
    }

    public static Label paragraph(String text, String... styles) {
        var label = label(text, styles);
        label.setWrapText(true);
        return label;
    }

    public static Button button(String text, Runnable action, String... styles) {
        var button = new Button(text);
        button.getStyleClass().addAll(styles);
        button.setMinWidth(Region.USE_PREF_SIZE);
        button.setOnAction(event -> {
            Sound.CLICK.play();
            action.run();
        });
        return button;
    }

    public static VBox panel(String title, Node... content) {
        var panel = new VBox(12);
        panel.getStyleClass().add("panel");
        if (title != null) panel.getChildren().add(label(title, "panel-title"));
        panel.getChildren().addAll(content);
        return panel;
    }

    public static HBox row(double gap, Node... content) {
        var row = new HBox(gap, content);
        row.setAlignment(Pos.CENTER_LEFT);
        return row;
    }

    public static Region spacer() {
        var spacer = new Region();
        HBox.setHgrow(spacer, Priority.ALWAYS);
        VBox.setVgrow(spacer, Priority.ALWAYS);
        return spacer;
    }

    /** Un chiffre et sa légende. */
    public static VBox stat(Label value, String caption) {
        value.getStyleClass().add("stat-value");
        var tile = new VBox(value, label(caption, "muted"));
        tile.getStyleClass().add("stat");
        HBox.setHgrow(tile, Priority.ALWAYS);
        return tile;
    }

    public static ScrollPane scroll(Node content) {
        var pane = new ScrollPane(content);
        pane.setFitToWidth(true);
        pane.setHbarPolicy(ScrollPane.ScrollBarPolicy.NEVER);
        VBox.setVgrow(pane, Priority.ALWAYS);
        return pane;
    }

    public static <T extends Region> T grow(T node) {
        node.setMaxSize(Double.MAX_VALUE, Double.MAX_VALUE);
        HBox.setHgrow(node, Priority.ALWAYS);
        VBox.setVgrow(node, Priority.ALWAYS);
        return node;
    }

    /** L'icône et le nom d'un joueur ou d'un bot. */
    public static HBox playerName(String username, boolean bot) {
        return row(8, (bot ? Icon.BOT : Icon.PERSON).draw(18, bot ? "#8f7bea" : Theme.GOLD), label(username, "strong"));
    }
}
