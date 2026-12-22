package fr.blockbeast.ui;

import fr.blockbeast.model.Battle;
import fr.blockbeast.model.Card;
import java.util.HashMap;
import java.util.Map;
import javafx.animation.Animation;
import javafx.animation.FadeTransition;
import javafx.animation.Interpolator;
import javafx.animation.KeyFrame;
import javafx.animation.KeyValue;
import javafx.animation.ParallelTransition;
import javafx.animation.PauseTransition;
import javafx.animation.RotateTransition;
import javafx.animation.ScaleTransition;
import javafx.animation.SequentialTransition;
import javafx.animation.Timeline;
import javafx.animation.TranslateTransition;
import javafx.geometry.Pos;
import javafx.scene.control.Button;
import javafx.scene.control.Label;
import javafx.scene.control.ProgressBar;
import javafx.scene.input.KeyCode;
import javafx.scene.layout.HBox;
import javafx.scene.layout.StackPane;
import javafx.scene.layout.VBox;
import javafx.util.Duration;

/** Rejoue un combat, coup par coup, tel que le serveur l'a tranché. */
public final class BattleReplay extends StackPane {
    private static final double CARD_WIDTH = 210;

    private final Battle battle;
    private final int mySide;
    private final Runnable close;
    private final Side[] sides;
    private final Particles particles = new Particles();
    private final Label comment = Ui.label(" ", "indice");
    private final Button faster;
    private final HBox controls;
    private Animation current;
    private double speed = 1;
    private int next;
    private boolean over;

    public BattleReplay(Battle battle, String me, Runnable close) {
        this.battle = battle;
        this.close = close;
        mySide = battle.attaquant().equals(me) ? 0 : 1;
        // Le joueur est toujours à gauche, qu'il ait attaqué ou non.
        sides = new Side[] {new Side(0), new Side(1)};
        getStyleClass().add("scene-combat");

        var arena = new HBox(70, sides[mySide], Ui.label("VS", "versus"), sides[1 - mySide]);
        arena.setAlignment(Pos.CENTER);
        faster = Ui.button("Vitesse ×1", this::toggleSpeed);
        controls = new HBox(12, faster, Ui.button("Aller au résultat", this::skip));
        controls.setAlignment(Pos.CENTER);
        var foot = new VBox(12, comment, controls);
        foot.setAlignment(Pos.BOTTOM_CENTER);
        foot.setPickOnBounds(false);
        foot.setPadding(new javafx.geometry.Insets(0, 0, 34, 0));
        getChildren().addAll(arena, foot, particles);

        setFocusTraversable(true);
        setOnKeyPressed(event -> {
            if (event.getCode() == KeyCode.SPACE || event.getCode() == KeyCode.ESCAPE) {
                if (over) close.run();
                else skip();
            } else if (event.getCode() == KeyCode.RIGHT) toggleSpeed();
        });
        play(new PauseTransition(Duration.millis(900)), this::strike);
    }

    /** Un camp : sa réserve en haut, sa carte active au milieu, sa barre de vie en dessous. */
    private final class Side extends VBox {
        private final int camp;
        private final double inward;
        private final Map<Integer, Integer> life = new HashMap<>();
        private final HBox bench = new HBox(8);
        private final StackPane ring = new StackPane();
        private final ProgressBar bar = new ProgressBar(1);
        private final Label points = Ui.label("", "strong");
        private int active;

        Side(int camp) {
            super(12);
            this.camp = camp;
            inward = camp == mySide ? 1 : -1;
            setAlignment(Pos.CENTER);
            for (Card card : team()) {
                life.put(card.id(), card.pv());
                bench.getChildren().add(new CardView(card, 62));
            }
            bench.setAlignment(Pos.CENTER);
            bar.setPrefWidth(CARD_WIDTH);
            bar.getStyleClass().add("vie");
            double height = CARD_WIDTH * CardView.HEIGHT / CardView.WIDTH;
            ring.setMinSize(CARD_WIDTH, height);
            getChildren().addAll(Ui.label(battle.side(camp), camp == mySide ? "camp-moi" : "camp-autre"), bench, ring, bar, points);
            enter(team().getFirst().id());
        }

        private java.util.List<Card> team() {
            return battle.equipes().get(camp);
        }

        private Card card(int id) {
            return team().stream().filter(c -> c.id() == id).findFirst().orElseThrow();
        }

        /** Fait entrer une carte ; elle arrive de l'extérieur. */
        void enter(int id) {
            active = id;
            var view = new CardView(card(id), CARD_WIDTH).glow(24);
            ring.getChildren().setAll(view);
            ring.setOpacity(1);
            ring.setRotate(0);
            ring.setTranslateY(0);
            showLife(life.get(id));
            bar.setProgress((double) life.get(id) / card(id).pv());
            var arriving = new TranslateTransition(Duration.millis(260), ring);
            arriving.setFromX(-inward * 260);
            arriving.setToX(0);
            arriving.setInterpolator(Interpolator.EASE_OUT);
            arriving.play();
            for (int i = 0; i < team().size(); i++) {
                int benched = team().get(i).id();
                bench.getChildren().get(i).setOpacity(life.get(benched) == 0 ? .2 : benched == id ? 1 : .65);
            }
        }

        void showLife(int value) {
            points.setText(value + " / " + card(active).pv() + " PV");
        }
    }

    private void play(Animation animation, Runnable then) {
        current = animation;
        animation.setRate(speed);
        animation.setOnFinished(event -> {
            if (!over) then.run();
        });
        animation.play();
    }

    private void strike() {
        if (next == battle.coups().size()) {
            finish();
            return;
        }
        Battle.Strike strike = battle.coups().get(next++);
        Side attacker = sides[strike.camp()], target = sides[1 - strike.camp()];
        boolean changed = false;
        if (attacker.active != strike.attaquant()) {
            attacker.enter(strike.attaquant());
            changed = true;
        }
        if (target.active != strike.cible()) {
            target.enter(strike.cible());
            changed = true;
        }
        var lunge = new TranslateTransition(Duration.millis(150), attacker.ring);
        lunge.setToX(attacker.inward * 95);
        lunge.setInterpolator(Interpolator.EASE_IN);
        play(new SequentialTransition(new PauseTransition(Duration.millis(changed ? 420 : 120)), lunge), () -> land(strike, attacker, target));
    }

    private void land(Battle.Strike strike, Side attacker, Side target) {
        (strike.critique() ? Sound.CRITICAL : Sound.HIT).play();
        target.life.put(strike.cible(), strike.pvRestants());
        target.showLife(strike.pvRestants());
        comment.setText(describe(strike, attacker, target));

        var bounds = target.ring.localToScene(target.ring.getBoundsInLocal());
        particles.burst(bounds.getCenterX(), bounds.getCenterY(), strike.critique() ? Theme.GOLD : "#ff6b4a", strike.critique() ? 46 : 18, strike.critique() ? 520 : 320);
        popDamage(strike, target);

        var back = new TranslateTransition(Duration.millis(190), attacker.ring);
        back.setToX(0);
        var shake = new TranslateTransition(Duration.millis(42), target.ring);
        shake.setFromX(-7);
        shake.setToX(7);
        shake.setAutoReverse(true);
        shake.setCycleCount(strike.critique() ? 8 : 4);
        var bleed = new Timeline(new KeyFrame(Duration.millis(260),
                new KeyValue(target.bar.progressProperty(), (double) strike.pvRestants() / target.card(strike.cible()).pv())));
        var impact = new SequentialTransition(new ParallelTransition(back, shake, bleed), new PauseTransition(Duration.millis(200)));
        play(impact, () -> {
            target.ring.setTranslateX(0);
            if (strike.pvRestants() == 0) knockOut(target);
            else strike();
        });
    }

    private static String describe(Battle.Strike strike, Side attacker, Side target) {
        String text = attacker.card(strike.attaquant()).nom() + " frappe " + target.card(strike.cible()).nom() + " : " + strike.degats();
        if (strike.critique()) text += ", coup critique !";
        if (strike.avantage() > 0) text += " Famille dominante.";
        if (strike.avantage() < 0) text += " Famille dominée.";
        return text;
    }

    private void popDamage(Battle.Strike strike, Side target) {
        var number = Ui.label("-" + strike.degats(), "degats", strike.critique() ? "critique" : strike.avantage() > 0 ? "avantage" : "normal");
        target.ring.getChildren().add(number);
        var rising = new TranslateTransition(Duration.millis(750), number);
        rising.setFromY(-20);
        rising.setToY(-130);
        rising.setInterpolator(Interpolator.EASE_OUT);
        var growing = new ScaleTransition(Duration.millis(160), number);
        growing.setFromX(.3);
        growing.setFromY(.3);
        growing.setToX(strike.critique() ? 1.5 : 1);
        growing.setToY(strike.critique() ? 1.5 : 1);
        var fading = new FadeTransition(Duration.millis(300), number);
        fading.setDelay(Duration.millis(450));
        fading.setToValue(0);
        var all = new ParallelTransition(rising, growing, fading);
        all.setRate(speed);
        all.setOnFinished(event -> target.ring.getChildren().remove(number));
        all.play();
    }

    private void knockOut(Side side) {
        Sound.KNOCKOUT.play();
        var falling = new TranslateTransition(Duration.millis(420), side.ring);
        falling.setToY(170);
        falling.setInterpolator(Interpolator.EASE_IN);
        var turning = new RotateTransition(Duration.millis(420), side.ring);
        turning.setToAngle(-side.inward * 38);
        var fading = new FadeTransition(Duration.millis(420), side.ring);
        fading.setToValue(0);
        play(new ParallelTransition(falling, turning, fading), this::strike);
    }

    private void toggleSpeed() {
        speed = speed == 1 ? 2.5 : 1;
        faster.setText(speed == 1 ? "Vitesse ×1" : "Vitesse ×2,5");
        if (current != null) current.setRate(speed);
    }

    private void skip() {
        if (over) return;
        if (current != null) current.stop();
        finish();
    }

    private void finish() {
        over = true;
        boolean won = battle.campGagnant() == mySide;
        (won ? Sound.VICTORY : Sound.DEFEAT).play();
        comment.setText("");
        controls.setVisible(false);

        var title = Ui.label(won ? "Victoire !" : "Défaite", won ? "victoire" : "defaite");
        var reward = Ui.label(won ? "Tu gagnes un booster." : battle.gagnant() + " l'emporte. Change d'équipe et retente ta chance.", "sur-titre");
        var back = Ui.button("Retour à l'arène", close, "primary");
        var banner = new VBox(12, title, reward, Ui.label("Gravé dans le bloc nº " + battle.bloc(), "muted"), back);
        banner.setAlignment(Pos.CENTER);
        banner.getStyleClass().add("bandeau");
        banner.setMaxHeight(USE_PREF_SIZE);
        getChildren().add(getChildren().indexOf(particles), banner);
        var growing = new ScaleTransition(Duration.millis(260), banner);
        growing.setFromY(0);
        growing.setToY(1);
        growing.setInterpolator(Interpolator.EASE_OUT);
        growing.play();
        if (won) for (int i = 1; i <= 3; i++) particles.burst(getWidth() * i / 4, getHeight() / 3, Theme.GOLD, 70, 560);
        back.requestFocus();
    }
}
