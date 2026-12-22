package fr.blockbeast.ui;

import fr.blockbeast.Game;
import fr.blockbeast.model.Profile;
import fr.blockbeast.net.Api;
import fr.blockbeast.net.Connection;
import java.io.IOException;
import java.io.UncheckedIOException;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.prefs.Preferences;
import javafx.animation.Animation;
import javafx.animation.Interpolator;
import javafx.animation.TranslateTransition;
import javafx.geometry.Pos;
import javafx.scene.Node;
import javafx.scene.control.Button;
import javafx.scene.control.Label;
import javafx.scene.control.PasswordField;
import javafx.scene.control.TextField;
import javafx.scene.layout.HBox;
import javafx.scene.layout.StackPane;
import javafx.util.Duration;

/** Connexion et inscription. */
public final class LoginView extends StackPane {
    /** Appelé une fois le joueur identifié. */
    public interface Entered {
        void enter(Connection connection, Api api, Game game);
    }

    private static final Preferences PREFERENCES = Preferences.userRoot().node("blockbeast");
    private static final List<String> SHOWCASE = List.of("C050", "C029", "C051", "C041", "C052");

    private final TextField server = new TextField(PREFERENCES.get("serveur", "localhost:8080"));
    private final TextField username = new TextField(PREFERENCES.get("pseudo", ""));
    private final PasswordField password = new PasswordField();
    private final Label message;
    private final HBox buttons;
    private final Entered entered;

    public LoginView(String notice, Entered entered) {
        this.entered = entered;
        getStyleClass().add("connexion");
        message = Ui.paragraph(notice, "erreur");
        username.setPromptText("Pseudo");
        password.setPromptText("Mot de passe (8 caractères ou plus)");
        server.setPromptText("adresse:port");
        username.setId("pseudo");
        password.setId("mot-de-passe");
        server.setId("serveur");

        Button login = Ui.button("Se connecter", () -> submit(false), "primary");
        login.setDefaultButton(true);
        Button register = Ui.button("Créer un compte", () -> submit(true));
        register.setId("inscription");
        buttons = Ui.row(10, login, register);

        var form = Ui.panel(null,
                Ui.label("BlockBeast", "logo"),
                Ui.paragraph("Collectionne 52 créatures, forge les tiennes, et laisse chaque action gravée dans une blockchain.", "muted"),
                username, password, buttons, message, Ui.label("Serveur", "muted"), server);
        form.setMaxSize(430, USE_PREF_SIZE);
        getChildren().addAll(showcase(), form);
    }

    private Node showcase() {
        var row = new HBox(26);
        row.setAlignment(Pos.CENTER);
        for (int i = 0; i < SHOWCASE.size(); i++) {
            var picture = new javafx.scene.image.ImageView(Artwork.of(SHOWCASE.get(i)));
            picture.setFitWidth(300);
            picture.setPreserveRatio(true);
            var floating = new TranslateTransition(Duration.seconds(3 + i * .35), picture);
            floating.setFromY(-14);
            floating.setToY(14);
            floating.setAutoReverse(true);
            floating.setCycleCount(Animation.INDEFINITE);
            floating.setInterpolator(Interpolator.EASE_BOTH);
            floating.play();
            row.getChildren().add(picture);
        }
        row.setOpacity(.35);
        row.setManaged(false);
        layoutBoundsProperty().addListener((o, before, size) ->
                row.resizeRelocate((size.getWidth() - 1700) / 2, 0, 1700, size.getHeight()));
        return row;
    }

    private void submit(boolean registering) {
        String name = username.getText().strip(), secret = password.getText(), address = server.getText().strip();
        String[] parts = address.split(":");
        int port;
        try {
            port = parts.length > 1 ? Integer.parseInt(parts[1]) : 8080;
        } catch (NumberFormatException e) {
            fail("L'adresse du serveur s'écrit nom:port, par exemple localhost:8080.");
            return;
        }
        message.setText("");
        buttons.setDisable(true);
        var game = new Game();
        // Se connecter peut prendre du temps : jamais sur le thread de l'interface.
        var opening = CompletableFuture.supplyAsync(() -> open(parts[0], port, game));
        opening.whenCompleteAsync((connection, error) -> {
            if (error != null) fail("Aucun serveur ne répond à l'adresse " + address + ".");
            else identify(connection, game, name, secret, registering, address);
        }, javafx.application.Platform::runLater);
    }

    private static Connection open(String host, int port, Game game) {
        try {
            return new Connection(host, port, game);
        } catch (IOException e) {
            throw new CompletionException(new UncheckedIOException(e));
        }
    }

    private void identify(Connection connection, Game game, String name, String secret, boolean registering, String address) {
        var api = new Api(connection);
        CompletableFuture<Profile> answer = registering ? api.register(name, secret) : api.login(name, secret);
        Ui.when(answer, profile -> {
            PREFERENCES.put("serveur", address);
            PREFERENCES.put("pseudo", profile.pseudo());
            Sound.REVEAL_RARE.play();
            game.start(api, profile);
            entered.enter(connection, api, game);
        }, error -> {
            connection.close();
            fail(error);
        });
    }

    private void fail(String text) {
        Sound.ERROR.play();
        message.setText(text);
        buttons.setDisable(false);
    }
}
