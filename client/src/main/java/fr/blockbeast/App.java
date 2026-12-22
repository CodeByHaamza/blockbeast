package fr.blockbeast;

import fr.blockbeast.net.Api;
import fr.blockbeast.net.Connection;
import fr.blockbeast.ui.LoginView;
import fr.blockbeast.ui.Shell;
import fr.blockbeast.ui.Theme;
import javafx.application.Application;
import javafx.scene.Parent;
import javafx.scene.Scene;
import javafx.stage.Stage;

public final class App extends Application {
    private Scene scene;
    private Connection connection;

    @Override
    public void start(Stage stage) {
        scene = new Scene(loginView(""), 1180, 780);
        Theme.apply(scene);
        stage.setTitle("BlockBeast");
        stage.getIcons().add(Theme.appIcon());
        stage.setMinWidth(1000);
        stage.setMinHeight(700);
        stage.setScene(scene);
        stage.show();
    }

    private Parent loginView(String message) {
        return new LoginView(message, this::enter);
    }

    private void enter(Connection opened, Api api, Game game) {
        connection = opened;
        game.onDisconnected(() -> scene.setRoot(loginView("La connexion au serveur est perdue.")));
        scene.setRoot(new Shell(api, game));
    }

    @Override
    public void stop() {
        if (connection != null) connection.close();
    }
}
