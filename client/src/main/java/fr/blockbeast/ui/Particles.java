package fr.blockbeast.ui;

import java.util.ArrayList;
import java.util.List;
import java.util.Random;
import javafx.animation.AnimationTimer;
import javafx.scene.canvas.Canvas;
import javafx.scene.canvas.GraphicsContext;
import javafx.scene.layout.Pane;
import javafx.scene.paint.Color;

/** Un calque d'étincelles, transparent à la souris, posé sur une scène animée. */
public final class Particles extends Pane {
    private static final double GRAVITY = 620;

    private static final class Spark {
        double x, y, vx, vy, age, life, size, spin;
        Color color;
    }

    private final Canvas canvas = new Canvas();
    private final List<Spark> sparks = new ArrayList<>();
    private final Random random = new Random();
    private final AnimationTimer timer = new AnimationTimer() {
        private long last;

        @Override
        public void handle(long now) {
            // Le premier appel, ou un appel après une pause, avance d'une image et pas plus.
            advance(Math.min(.033, (now - last) / 1e9));
            last = now;
        }
    };

    public Particles() {
        setMouseTransparent(true);
        canvas.widthProperty().bind(widthProperty());
        canvas.heightProperty().bind(heightProperty());
        getChildren().add(canvas);
    }

    /** Une gerbe partant du point donné, en coordonnées de la scène. */
    public void burst(double sceneX, double sceneY, String color, int count, double power) {
        var origin = sceneToLocal(sceneX, sceneY);
        for (int i = 0; i < count; i++) {
            var spark = new Spark();
            double angle = random.nextDouble() * 2 * Math.PI, speed = power * (.25 + .75 * random.nextDouble());
            spark.x = origin.getX();
            spark.y = origin.getY();
            spark.vx = Math.cos(angle) * speed;
            spark.vy = Math.sin(angle) * speed - power * .35;
            spark.life = .5 + random.nextDouble() * .9;
            spark.size = 3 + random.nextDouble() * 6;
            spark.spin = random.nextDouble() * 360;
            spark.color = Color.web(color).interpolate(Color.WHITE, random.nextDouble() * .7);
            sparks.add(spark);
        }
        timer.start();
    }

    private void advance(double dt) {
        GraphicsContext g = canvas.getGraphicsContext2D();
        g.clearRect(0, 0, getWidth(), getHeight());
        sparks.removeIf(s -> (s.age += dt) > s.life);
        for (Spark s : sparks) {
            s.vy += GRAVITY * dt;
            s.vx *= 1 - 1.2 * dt;
            s.x += s.vx * dt;
            s.y += s.vy * dt;
            double fade = 1 - s.age / s.life;
            g.setGlobalAlpha(fade);
            g.setFill(s.color);
            g.save();
            g.translate(s.x, s.y);
            g.rotate(s.spin + s.age * 400);
            g.fillRect(-s.size / 2, -s.size / 2, s.size, s.size);
            g.restore();
        }
        g.setGlobalAlpha(1);
        if (sparks.isEmpty()) timer.stop();
    }
}
