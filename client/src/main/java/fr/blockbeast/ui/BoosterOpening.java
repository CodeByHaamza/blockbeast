package fr.blockbeast.ui;

import fr.blockbeast.model.Card;
import fr.blockbeast.model.Rarity;
import java.util.Comparator;
import java.util.List;
import java.util.Set;
import javafx.animation.Animation;
import javafx.animation.FadeTransition;
import javafx.animation.Interpolator;
import javafx.animation.KeyFrame;
import javafx.animation.KeyValue;
import javafx.animation.ParallelTransition;
import javafx.animation.PauseTransition;
import javafx.animation.RotateTransition;
import javafx.animation.ScaleTransition;
import javafx.animation.Timeline;
import javafx.animation.TranslateTransition;
import javafx.geometry.Pos;
import javafx.scene.Group;
import javafx.scene.Node;
import javafx.scene.control.Label;
import javafx.scene.effect.BlurType;
import javafx.scene.effect.DropShadow;
import javafx.scene.input.KeyCode;
import javafx.scene.layout.HBox;
import javafx.scene.layout.StackPane;
import javafx.scene.layout.VBox;
import javafx.scene.paint.Color;
import javafx.scene.paint.CycleMethod;
import javafx.scene.paint.LinearGradient;
import javafx.scene.paint.RadialGradient;
import javafx.scene.paint.Stop;
import javafx.scene.shape.Circle;
import javafx.scene.shape.Polygon;
import javafx.scene.shape.Rectangle;
import javafx.util.Duration;

/**
 * L'ouverture d'un booster : le paquet tremble, la lumière qui s'en échappe trahit la meilleure
 * carte, il se déchire, puis chaque carte se retourne.
 */
public final class BoosterOpening extends StackPane {
    private static final double CARD_WIDTH = 220;
    private static final double PACK_WIDTH = 230;
    private static final double PACK_HEIGHT = 330;
    private static final int SHAKES = 3;

    private final List<Card> cards;
    private final Set<String> alreadyOwned;
    private final Card best;
    private final Particles particles = new Particles();
    private final StackPane stage = new StackPane();
    private final HBox table = new HBox(34);
    private final Label hint = Ui.label("Clique sur le booster, ou appuie sur Espace", "indice");
    private final HBox actions;
    private final Group rays = rays();
    private Runnable next = this::shake;
    private int revealed;
    private Rarity brightest;

    public BoosterOpening(List<Card> cards, Set<String> alreadyOwned, int boostersLeft, Runnable again, Runnable close) {
        this.cards = cards;
        this.alreadyOwned = alreadyOwned;
        best = cards.stream().max(Comparator.comparing(Card::rarete)).orElseThrow();
        getStyleClass().add("scene-booster");

        table.setAlignment(Pos.CENTER);
        actions = new HBox(12, Ui.button("Ranger les cartes", close, "primary"));
        if (boostersLeft > 0) actions.getChildren().add(Ui.button("Ouvrir le suivant (" + boostersLeft + ")", again));
        actions.setAlignment(Pos.CENTER);
        actions.setVisible(false);
        var foot = new VBox(14, hint, actions);
        foot.setAlignment(Pos.BOTTOM_CENTER);
        foot.setPickOnBounds(false);
        foot.setPadding(new javafx.geometry.Insets(0, 0, 40, 0));

        stage.getChildren().addAll(rays, pack());
        getChildren().addAll(stage, foot, particles);
        setFocusTraversable(true);
        setOnKeyPressed(event -> {
            if (event.getCode() == KeyCode.SPACE || event.getCode() == KeyCode.ENTER || event.getCode() == KeyCode.RIGHT) next.run();
            else if (event.getCode() == KeyCode.ESCAPE && revealed == cards.size()) close.run();
        });
    }

    // ------------------------------------------------------------- le paquet

    private final Group packTop = new Group();
    private final Group packBody = new Group();
    private final StackPane pack = new StackPane();
    private Animation floating;

    private Node pack() {
        var foil = new LinearGradient(0, 0, 1, 1, true, CycleMethod.NO_CYCLE,
                new Stop(0, Color.web("#ff7a4d")), new Stop(.45, Color.web("#c2307f")), new Stop(1, Color.web("#4a2bb8")));
        var body = new Rectangle(0, 34, PACK_WIDTH, PACK_HEIGHT - 34);
        body.setFill(foil);
        var glint = new Polygon(0, 120, 0, 60, PACK_WIDTH, 210, PACK_WIDTH, 300);
        glint.setFill(Color.web("#ffffff", .13));
        var emblem = Icon.PACK.draw(110, "#ffe9b0");
        emblem.setLayoutX(PACK_WIDTH / 2 - 55);
        emblem.setLayoutY(95);
        var name = Ui.label("BlockBeast", "logo-paquet");
        name.setPrefWidth(PACK_WIDTH);
        name.setAlignment(Pos.CENTER);
        name.setLayoutY(228);
        var count = Ui.label("3 créatures à collectionner", "legende-paquet");
        count.setPrefWidth(PACK_WIDTH);
        count.setAlignment(Pos.CENTER);
        count.setLayoutY(280);
        packBody.getChildren().addAll(body, glint, emblem, name, count, teeth(PACK_HEIGHT, 8));

        var strip = new Rectangle(0, 6, PACK_WIDTH, 28);
        strip.setFill(Color.web("#ffb347"));
        packTop.getChildren().addAll(strip, teeth(6, -8));

        pack.getChildren().add(new Group(packBody, packTop));
        pack.setMaxSize(PACK_WIDTH, PACK_HEIGHT);
        pack.setEffect(new DropShadow(40, Color.web("#000000", .7)));
        pack.setOnMouseClicked(event -> next.run());
        pack.getStyleClass().add("carte-active");

        var move = new TranslateTransition(Duration.seconds(1.6), pack);
        move.setFromY(-8);
        move.setToY(8);
        move.setAutoReverse(true);
        move.setCycleCount(Animation.INDEFINITE);
        move.setInterpolator(Interpolator.EASE_BOTH);
        move.play();
        floating = move;
        return pack;
    }

    /** Le bord dentelé du sachet. */
    private static Polygon teeth(double y, double depth) {
        var edge = new Polygon();
        edge.getPoints().addAll(0., y);
        int count = 23;
        for (int i = 0; i < count; i++) {
            edge.getPoints().addAll((i + .5) * PACK_WIDTH / count, y + depth);
            edge.getPoints().addAll((i + 1) * PACK_WIDTH / count, y);
        }
        edge.setFill(depth < 0 ? Color.web("#ffb347") : Color.web("#5a2bb0"));
        return edge;
    }

    /** Trois secousses de plus en plus fortes, et une lumière de la couleur de la meilleure carte. */
    private void shake() {
        next = () -> {};
        floating.stop();
        hint.setText("");
        var light = new DropShadow(BlurType.GAUSSIAN, Color.web(best.rarete().color()), 0, .55, 0, 0);
        pack.setEffect(light);
        shake(1, light);
    }

    private void shake(int step, DropShadow light) {
        if (step > SHAKES) {
            tear();
            return;
        }
        Sound.SHAKE.play();
        double angle = 2.5 * step;
        var shaking = new RotateTransition(Duration.millis(45), pack);
        shaking.setFromAngle(-angle);
        shaking.setToAngle(angle);
        shaking.setAutoReverse(true);
        shaking.setCycleCount(8);
        var glowing = new Timeline(new KeyFrame(Duration.millis(360), new KeyValue(light.radiusProperty(), 45. * step)));
        var growing = new ScaleTransition(Duration.millis(360), pack);
        growing.setToX(1 + .05 * step);
        growing.setToY(1 + .05 * step);
        var together = new ParallelTransition(shaking, glowing, growing);
        together.setOnFinished(event -> {
            pack.setRotate(0);
            pause(170, () -> shake(step + 1, light));
        });
        together.play();
    }

    private void tear() {
        Sound.TEAR.play();
        var strip = new TranslateTransition(Duration.millis(480), packTop);
        strip.setToX(260);
        strip.setToY(-190);
        var spin = new RotateTransition(Duration.millis(480), packTop);
        spin.setToAngle(75);
        var drop = new TranslateTransition(Duration.millis(520), packBody);
        drop.setDelay(Duration.millis(260));
        drop.setToY(620);
        drop.setInterpolator(Interpolator.EASE_IN);
        var vanish = new FadeTransition(Duration.millis(300), pack);
        vanish.setDelay(Duration.millis(480));
        vanish.setToValue(0);

        var flash = new Circle(60, new RadialGradient(0, 0, .5, .5, .5, true, CycleMethod.NO_CYCLE,
                new Stop(0, Color.WHITE), new Stop(.4, Color.web(best.rarete().color(), .8)), new Stop(1, Color.TRANSPARENT)));
        stage.getChildren().add(flash);
        var flashing = new ScaleTransition(Duration.millis(420), flash);
        flashing.setDelay(Duration.millis(180));
        flashing.setToX(22);
        flashing.setToY(22);
        var fading = new FadeTransition(Duration.millis(520), flash);
        fading.setDelay(Duration.millis(260));
        fading.setToValue(0);

        pause(180, () -> burst(pack, best.rarete().color(), 90, 620));
        var all = new ParallelTransition(strip, spin, drop, vanish, flashing, fading);
        all.setOnFinished(event -> deal());
        all.play();
    }

    // ------------------------------------------------------------- les cartes

    private void deal() {
        stage.getChildren().setAll(rays, table);
        for (int i = 0; i < cards.size(); i++) {
            var slot = new Slot(cards.get(i));
            table.getChildren().add(slot);
            slot.setTranslateY(520);
            slot.setRotate((i - 1) * 24);
            var arriving = new TranslateTransition(Duration.millis(420), slot);
            arriving.setToY(0);
            arriving.setInterpolator(Interpolator.SPLINE(.15, .8, .3, 1));
            var straight = new RotateTransition(Duration.millis(420), slot);
            straight.setToAngle(0);
            var both = new ParallelTransition(arriving, straight);
            both.setDelay(Duration.millis(130L * i));
            both.play();
            pause(130 * i, Sound.WHOOSH::play);
        }
        hint.setText("Retourne les cartes : clic, Espace ou →");
        pause(650, () -> next = this::flipNext);
    }

    private void flipNext() {
        table.getChildren().stream().map(Slot.class::cast).filter(slot -> !slot.flipped).findFirst().ifPresent(Slot::flip);
    }

    private final class Slot extends VBox {
        private final Card card;
        private final StackPane holder = new StackPane(back());
        private boolean flipped;

        Slot(Card card) {
            super(14);
            this.card = card;
            setAlignment(Pos.CENTER);
            var caption = Ui.label(" ", "indice");
            getChildren().addAll(holder, caption);
            holder.getStyleClass().add("carte-active");
            holder.setOnMouseClicked(event -> flip());
        }

        void flip() {
            if (flipped) return;
            flipped = true;
            Sound.WHOOSH.play();
            var closing = new ScaleTransition(Duration.millis(150), holder);
            closing.setToX(0);
            closing.setInterpolator(Interpolator.EASE_IN);
            closing.setOnFinished(event -> show());
            closing.play();
        }

        private void show() {
            var view = new CardView(card, CARD_WIDTH).glow(card.rarete().shines() ? 60 : 26).shineForever();
            holder.getChildren().setAll(view);
            var opening = new ScaleTransition(Duration.millis(190), holder);
            opening.setToX(1);
            opening.setInterpolator(Interpolator.EASE_OUT);
            opening.setOnFinished(event -> celebrate());
            opening.play();
        }

        private void celebrate() {
            Rarity rarity = card.rarete();
            boolean isNew = !alreadyOwned.contains(card.modele());
            var caption = (Label) getChildren().get(1);
            caption.setText(isNew ? "Nouvelle !" : "Déjà dans l'album");
            caption.getStyleClass().add(isNew ? "nouvelle" : "muted");
            alreadyOwned.add(card.modele());
            soundOf(rarity).play();
            wave(holder, rarity.color());
            burst(holder, rarity.color(), 14 + 26 * rarity.ordinal(), 260 + 90 * rarity.ordinal());
            var pop = new ScaleTransition(Duration.millis(140), holder);
            pop.setToX(1.1);
            pop.setToY(1.1);
            pop.setAutoReverse(true);
            pop.setCycleCount(2);
            pop.play();
            if (rarity.shines() && (brightest == null || rarity.compareTo(brightest) > 0)) shineBehind(rarity);
            if (rarity == Rarity.LEGENDARY || rarity == Rarity.MYTHIC) quake();
            if (++revealed == cards.size()) finish();
        }
    }

    private static Node back() {
        var back = new StackPane(Icon.PACK.draw(CARD_WIDTH * .45, Theme.GOLD));
        back.getStyleClass().add("carte-dos");
        double height = CARD_WIDTH * CardView.HEIGHT / CardView.WIDTH;
        back.setMinSize(CARD_WIDTH, height);
        back.setMaxSize(CARD_WIDTH, height);
        return back;
    }

    private static Sound soundOf(Rarity rarity) {
        return switch (rarity) {
            case COMMON, UNCOMMON, FORGED -> Sound.REVEAL;
            case RARE -> Sound.REVEAL_RARE;
            case EPIC, LEGENDARY -> Sound.REVEAL_EPIC;
            case MYTHIC -> Sound.REVEAL_MYTHIC;
        };
    }

    private void finish() {
        hint.setText("");
        next = () -> {};
        pause(450, () -> {
            actions.setVisible(true);
            actions.getChildren().getFirst().requestFocus();
        });
    }

    // --------------------------------------------------------------- effets

    /** Un anneau qui s'élargit derrière la carte. */
    private void wave(Node origin, String color) {
        var center = sceneToLocal(center(origin));
        var ring = new Circle(center.getX(), center.getY(), 90, Color.TRANSPARENT);
        ring.setStroke(Color.web(color));
        ring.setStrokeWidth(9);
        ring.setManaged(false);
        getChildren().addFirst(ring); // derrière les cartes
        var growing = new ScaleTransition(Duration.millis(520), ring);
        growing.setToX(3.2);
        growing.setToY(3.2);
        var fading = new FadeTransition(Duration.millis(520), ring);
        fading.setToValue(0);
        var both = new ParallelTransition(growing, fading);
        both.setOnFinished(event -> getChildren().remove(ring));
        both.play();
    }

    private void burst(Node origin, String color, int count, double power) {
        var center = center(origin);
        particles.burst(center.getX(), center.getY(), color, count, power);
    }

    private static javafx.geometry.Point2D center(Node node) {
        var bounds = node.localToScene(node.getBoundsInLocal());
        return new javafx.geometry.Point2D(bounds.getCenterX(), bounds.getCenterY());
    }

    private Group rays() {
        var group = new Group();
        for (int i = 0; i < 16; i++) {
            var ray = new Polygon(0, 0, 900, -70, 900, 70);
            ray.setRotate(0);
            ray.getTransforms().add(new javafx.scene.transform.Rotate(i * 22.5));
            group.getChildren().add(ray);
        }
        group.setOpacity(0);
        group.setManaged(false);
        group.setMouseTransparent(true);
        layoutBoundsProperty().addListener((o, before, size) -> {
            group.setLayoutX(size.getWidth() / 2);
            group.setLayoutY(size.getHeight() / 2);
        });
        return group;
    }

    /** Des rayons tournants, à la couleur de la plus belle carte retournée. */
    private void shineBehind(Rarity rarity) {
        brightest = rarity;
        var fill = new RadialGradient(0, 0, 0, 0, 900, false, CycleMethod.NO_CYCLE,
                new Stop(0, Color.web(rarity.color(), .55)), new Stop(.75, Color.TRANSPARENT));
        rays.getChildren().forEach(ray -> ((Polygon) ray).setFill(fill));
        var appearing = new FadeTransition(Duration.millis(400), rays);
        appearing.setToValue(1);
        appearing.play();
        var turning = new RotateTransition(Duration.seconds(26), rays);
        turning.setByAngle(360);
        turning.setInterpolator(Interpolator.LINEAR);
        turning.setCycleCount(Animation.INDEFINITE);
        turning.play();
    }

    private void quake() {
        var quake = new TranslateTransition(Duration.millis(38), stage);
        quake.setFromX(-9);
        quake.setToX(9);
        quake.setAutoReverse(true);
        quake.setCycleCount(12);
        quake.setOnFinished(event -> stage.setTranslateX(0));
        quake.play();
    }

    private static void pause(double millis, Runnable action) {
        var pause = new PauseTransition(Duration.millis(millis));
        pause.setOnFinished(event -> action.run());
        pause.play();
    }
}
