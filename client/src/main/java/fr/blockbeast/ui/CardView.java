package fr.blockbeast.ui;

import fr.blockbeast.model.Card;
import javafx.animation.Animation;
import javafx.animation.Interpolator;
import javafx.animation.ScaleTransition;
import javafx.animation.TranslateTransition;
import javafx.css.PseudoClass;
import javafx.geometry.Pos;
import javafx.scene.Node;
import javafx.scene.control.Tooltip;
import javafx.scene.effect.ColorAdjust;
import javafx.scene.effect.DropShadow;
import javafx.scene.image.ImageView;
import javafx.scene.input.KeyCode;
import javafx.scene.input.MouseButton;
import javafx.scene.layout.HBox;
import javafx.scene.layout.Pane;
import javafx.scene.layout.StackPane;
import javafx.scene.layout.VBox;
import javafx.scene.paint.Color;
import javafx.scene.paint.CycleMethod;
import javafx.scene.paint.LinearGradient;
import javafx.scene.paint.Stop;
import javafx.scene.shape.Circle;
import javafx.scene.shape.Rectangle;
import javafx.scene.transform.Scale;
import javafx.util.Duration;

/** Une carte à collectionner, dessinée une fois et mise à l'échelle partout. */
public final class CardView extends Pane {
    public static final double WIDTH = 200;
    public static final double HEIGHT = 266;
    private static final PseudoClass CHOSEN = PseudoClass.getPseudoClass("choisie");

    private final Card card;
    private final StackPane face = new StackPane();
    private final Rectangle shine = new Rectangle(90, HEIGHT * 1.6);
    private final TranslateTransition shining = new TranslateTransition(Duration.seconds(1.6), shine);

    public CardView(Card card, double width) {
        this.card = card;
        var content = new VBox(6, header(), artwork(), rarity(), stats());
        content.getStyleClass().add("carte-contenu");
        face.getStyleClass().add("carte");
        face.setStyle("-couleur-rarete: " + card.rarete().color() + ";");
        face.setPrefSize(WIDTH, HEIGHT);
        face.setMinSize(WIDTH, HEIGHT);
        face.setMaxSize(WIDTH, HEIGHT);
        face.getChildren().add(content);
        if (card.rarete().shines()) face.getChildren().add(shineLayer());
        face.getTransforms().add(new Scale(width / WIDTH, width / WIDTH));
        getChildren().add(face);
        // Taille fixe : ni le halo ni le cerclage ne doivent pousser les voisines.
        setMinSize(width, width * HEIGHT / WIDTH);
        setMaxSize(width, width * HEIGHT / WIDTH);
        var details = new Tooltip(card.description());
        details.setWrapText(true);
        details.setMaxWidth(280);
        details.setShowDelay(Duration.millis(500));
        Tooltip.install(this, details);
    }

    public Card card() {
        return card;
    }

    private Node header() {
        var name = Ui.label(card.nom(), "carte-nom");
        name.setMaxWidth(140);
        name.setMinHeight(24);
        if (card.nom().length() > 14) name.setStyle("-fx-font-size: 13px;");
        var badge = new StackPane(new Circle(13, Color.web(card.famille().color())), Icon.of(card.famille()).draw(15, "#ffffff"));
        badge.setMaxSize(26, 26);
        return Ui.row(4, name, Ui.spacer(), badge);
    }

    private Node artwork() {
        var image = new ImageView(Artwork.of(card.artwork()));
        image.setFitWidth(178);
        image.setFitHeight(133.5);
        var frame = new Rectangle(178, 133.5);
        frame.setArcWidth(14);
        frame.setArcHeight(14);
        image.setClip(frame);
        return image;
    }

    private Node rarity() {
        var label = Ui.label(card.rarete().label().toUpperCase(), "carte-rarete");
        label.setMaxWidth(Double.MAX_VALUE);
        label.setAlignment(Pos.CENTER);
        return label;
    }

    private Node stats() {
        return new VBox(4,
                new HBox(stat(Icon.SWORD, "#ff8a5c", card.atk()), stat(Icon.SHIELD, "#6cb8ff", card.def())),
                new HBox(stat(Icon.HEART, "#ff6b81", card.pv()), stat(Icon.BOLT, "#ffd34d", card.vitesse())));
    }

    private static Node stat(Icon icon, String color, int value) {
        var stat = Ui.row(6, icon.draw(16, color), Ui.label(String.valueOf(value), "carte-chiffre"));
        stat.setPrefWidth(89);
        stat.setPadding(new javafx.geometry.Insets(0, 0, 0, 14));
        return stat;
    }

    private Node shineLayer() {
        shine.setRotate(20);
        shine.setMouseTransparent(true);
        var glow = Color.web(card.rarete().color()).interpolate(Color.WHITE, .55);
        shine.setFill(new LinearGradient(0, 0, 1, 0, true, CycleMethod.NO_CYCLE,
                new Stop(0, Color.TRANSPARENT), new Stop(.35, Color.web("#7dfcff", .22)), new Stop(.5, glow.deriveColor(0, 1, 1, .5)),
                new Stop(.65, Color.web("#ff9cf5", .22)), new Stop(1, Color.TRANSPARENT)));
        shine.setManaged(false); // plus haut que la carte : il ne doit pas l'agrandir
        shine.setLayoutX(WIDTH / 2 - 45);
        shine.setLayoutY(-HEIGHT * .3);
        shine.setTranslateX(-WIDTH);
        shining.setFromX(-WIDTH);
        shining.setToX(WIDTH);
        shining.setInterpolator(Interpolator.EASE_BOTH);
        var layer = new Pane(shine);
        layer.setMouseTransparent(true);
        layer.setMaxSize(WIDTH, HEIGHT);
        var edge = new Rectangle(WIDTH, HEIGHT);
        edge.setArcWidth(28);
        edge.setArcHeight(28);
        layer.setClip(edge);
        setOnMouseEntered(event -> shining.playFromStart());
        return layer;
    }

    /** Fait passer le reflet en boucle, tant que la carte est à l'affiche. */
    public CardView shineForever() {
        shining.setCycleCount(Animation.INDEFINITE);
        shining.setDelay(Duration.millis(300));
        if (card.rarete().shines()) shining.play();
        return this;
    }

    /** Halo de la couleur de la rareté. */
    public CardView glow(double radius) {
        face.setEffect(new DropShadow(radius, Color.web(card.rarete().color())));
        return this;
    }

    /** Une carte de l'album qu'on ne possède pas encore. */
    public CardView missing() {
        face.setEffect(new ColorAdjust(0, -1, -.55, -.2));
        face.setOpacity(.6);
        return this;
    }

    public void setChosen(boolean chosen) {
        face.pseudoClassStateChanged(CHOSEN, chosen);
    }

    /** Rend la carte cliquable, à la souris comme au clavier (Entrée ou Espace). */
    public CardView onPick(Runnable action) {
        getStyleClass().add("carte-active");
        setFocusTraversable(true);
        focusedProperty().addListener((o, before, focused) -> face.pseudoClassStateChanged(PseudoClass.getPseudoClass("visee"), focused));
        hoverProperty().addListener((o, before, hover) -> lift(hover ? 1.04 : 1));
        setOnMouseClicked(event -> {
            if (event.getButton() == MouseButton.PRIMARY) pick(action);
        });
        setOnKeyPressed(event -> {
            if (event.getCode() == KeyCode.ENTER || event.getCode() == KeyCode.SPACE) {
                pick(action);
                event.consume();
            }
        });
        return this;
    }

    private void pick(Runnable action) {
        Sound.SELECT.play();
        requestFocus();
        action.run();
    }

    private void lift(double scale) {
        var lift = new ScaleTransition(Duration.millis(120), this);
        lift.setToX(scale);
        lift.setToY(scale);
        lift.play();
    }
}
