package fr.blockbeast;

import java.awt.image.BufferedImage;
import java.io.File;
import java.io.IOException;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import javafx.application.Application;
import javafx.application.Platform;
import javafx.event.ActionEvent;
import javafx.event.Event;
import javafx.scene.Node;
import javafx.scene.Scene;
import javafx.scene.control.ButtonBase;
import javafx.scene.control.TextInputControl;
import javafx.scene.control.ToggleButton;
import javafx.scene.image.WritableImage;
import javafx.scene.input.KeyCode;
import javafx.scene.input.KeyEvent;
import javafx.stage.Stage;
import javafx.stage.Window;
import javax.imageio.ImageIO;

/**
 * Parcourt toute l'interface face à un vrai serveur et photographie chaque écran. Sert de test de
 * bout en bout et fournit les images de la documentation.
 *
 * <pre>java -cp ... fr.blockbeast.ScreenTour hôte:port pseudo dossier</pre>
 */
public final class ScreenTour {
    private static final long STEP_TIMEOUT_MS = 20_000;

    private final File folder;
    private int count;

    private ScreenTour(File folder) {
        this.folder = folder;
    }

    public static void main(String[] args) {
        Thread.setDefaultUncaughtExceptionHandler((thread, error) -> fail(error));
        Thread.ofPlatform().start(() -> {
            try {
                new ScreenTour(new File(args[2])).run(args[0], args[1]);
                System.exit(0);
            } catch (Throwable error) {
                fail(error);
            }
        });
        Application.launch(App.class);
    }

    private static void fail(Throwable error) {
        error.printStackTrace();
        Runtime.getRuntime().halt(1);
    }

    private void run(String server, String username) throws Exception {
        await("#pseudo");
        Thread.sleep(600);
        shoot("connexion");
        type("#serveur", server);
        type("#pseudo", username);
        type("#mot-de-passe", "mot de passe de test");
        fire("#inscription");
        await(".fenetre");
        Thread.sleep(1500);
        shoot("accueil");

        fire("#onglet-3");
        Thread.sleep(700);
        shoot("atelier");
        for (int booster = 0; booster < 3; booster++) {
            fire("#ouvrir");
            await(".scene-booster");
            Thread.sleep(500);
            if (booster == 0) shoot("booster-paquet");
            press(KeyCode.SPACE);
            Thread.sleep(1500);
            if (booster == 0) shoot("booster-lumiere");
            Thread.sleep(3200);
            for (int card = 0; card < 3; card++) {
                press(KeyCode.SPACE);
                Thread.sleep(card == 2 ? 480 : 650);
            }
            shoot("booster-cartes");
            Thread.sleep(900);
            press(KeyCode.ESCAPE);
            Thread.sleep(500);
        }

        fire("#onglet-2");
        Thread.sleep(900);
        shoot("collection");
        fire("#onglet-5");
        Thread.sleep(900);
        shoot("marche");
        fire("#onglet-4");
        Thread.sleep(900);
        shoot("arene");
        chooseBot();
        fire(".fenetre .primary");
        await(".scene-combat");
        Thread.sleep(2300);
        shoot("combat");
        Thread.sleep(2500);
        shoot("combat");
        press(KeyCode.SPACE);
        Thread.sleep(700);
        shoot("combat-fin");
        fire(".bandeau .primary");
        Thread.sleep(500);
        fire("#onglet-6");
        Thread.sleep(1200);
        shoot("chaine");
        cheat();
        shoot("triche");
    }

    /** Modifie un ancien bloc : tous ceux qui suivent doivent virer au rouge. */
    private void cheat() throws Exception {
        onFx(() -> find("#chaine").requestFocus());
        for (int back = 0; back < 4; back++) press(KeyCode.LEFT);
        onFx(() -> ((ToggleButton) find("#tricher")).fire());
        onFx(() -> {
            var content = (TextInputControl) find("#contenu-bloc");
            content.setText(content.getText().replace("}", ",\"boosters\":999}"));
        });
        Thread.sleep(500);
        onFx(() -> {
            if (scene().getRoot().lookupAll(".cube.rompu").size() != 5) throw new IllegalStateException("la triche ne se voit pas");
        });
    }

    /** Seul un bot est sûr de répondre au défi. */
    private static void chooseBot() throws Exception {
        onFx(() -> scene().getRoot().lookupAll(".ligne").stream()
                .map(ToggleButton.class::cast)
                .filter(line -> line.getUserData().toString().startsWith("Bot"))
                .findFirst()
                .orElseThrow(() -> new IllegalStateException("aucun bot connecté"))
                .setSelected(true));
    }

    private static Scene scene() {
        return Window.getWindows().stream().filter(Stage.class::isInstance).findFirst().map(Window::getScene).orElse(null);
    }

    private static Node find(String selector) {
        return scene() == null ? null : scene().lookup(selector);
    }

    private interface Action {
        void run() throws Exception;
    }

    /** Exécute sur le thread de JavaFX, attend la fin et propage l'erreur éventuelle. */
    private static void onFx(Action action) throws Exception {
        var done = new CountDownLatch(1);
        var error = new Exception[1];
        Platform.runLater(() -> {
            try {
                action.run();
            } catch (Exception e) {
                error[0] = e;
            }
            done.countDown();
        });
        if (!done.await(STEP_TIMEOUT_MS, TimeUnit.MILLISECONDS)) throw new IllegalStateException("interface bloquée");
        if (error[0] != null) throw error[0];
    }

    private static void await(String selector) throws Exception {
        long limit = System.currentTimeMillis() + STEP_TIMEOUT_MS;
        var found = new boolean[1];
        while (!found[0]) {
            if (System.currentTimeMillis() > limit) throw new IllegalStateException("jamais affiché : " + selector);
            Thread.sleep(100);
            onFx(() -> found[0] = find(selector) != null);
        }
    }

    private static void type(String selector, String text) throws Exception {
        onFx(() -> ((TextInputControl) find(selector)).setText(text));
    }

    private static void fire(String selector) throws Exception {
        onFx(() -> {
            var button = (ButtonBase) find(selector);
            if (button.isDisabled()) throw new IllegalStateException("bouton inactif : " + selector);
            Event.fireEvent(button, new ActionEvent());
        });
    }

    private static void press(KeyCode code) throws Exception {
        onFx(() -> {
            Node target = scene().getFocusOwner();
            Event.fireEvent(target == null ? scene().getRoot() : target, new KeyEvent(KeyEvent.KEY_PRESSED, "", "", code, false, false, false, false));
        });
    }

    private void shoot(String name) throws Exception {
        if (!folder.isDirectory()) return; // simple parcours, sans images
        onFx(() -> save(scene().snapshot(null), name));
    }

    private void save(WritableImage shot, String name) throws IOException {
        int width = (int) shot.getWidth(), height = (int) shot.getHeight();
        var image = new BufferedImage(width, height, BufferedImage.TYPE_INT_RGB);
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) image.setRGB(x, y, shot.getPixelReader().getArgb(x, y));
        ImageIO.write(image, "png", new File(folder, "%02d-%s.png".formatted(++count, name)));
    }
}
