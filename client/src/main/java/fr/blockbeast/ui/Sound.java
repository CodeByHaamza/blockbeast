package fr.blockbeast.ui;

import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.DoubleUnaryOperator;
import javafx.beans.property.BooleanProperty;
import javafx.beans.property.SimpleBooleanProperty;
import javax.sound.sampled.AudioFormat;
import javax.sound.sampled.AudioSystem;
import javax.sound.sampled.LineUnavailableException;
import javax.sound.sampled.SourceDataLine;

/** Les bruitages, calculés par le programme : aucun fichier audio. */
public enum Sound {
    CLICK(.05, t -> tone(660, t) * fall(t, 60)),
    SELECT(.12, t -> tone(t < .05 ? 520 : 780, t) * fall(t, 18)),
    ERROR(.25, t -> square(t < .1 ? 190 : 140, t) * .4 * fall(t, 9)),
    NOTIFY(.4, t -> bell(880, t, 0) + bell(1320, t, .1)),
    SHAKE(.35, t -> noise(t) * .35 * Math.abs(Math.sin(t * 60)) * fall(t, 6) + tone(70, t) * .5 * fall(t, 6)),
    TEAR(.55, t -> noise(t) * (t < .28 ? t * 3 : fall(t - .28, 14)) + tone(90 + 900 * t, t) * .3 * fall(t, 5)),
    WHOOSH(.22, t -> noise(t) * .3 * Math.sin(Math.PI * t / .22)),
    REVEAL(.5, t -> bell(523, t, 0) + bell(659, t, .07)),
    REVEAL_RARE(.9, t -> bell(523, t, 0) + bell(659, t, .08) + bell(784, t, .16) + bell(1047, t, .24)),
    REVEAL_EPIC(1.5, t -> arpeggio(t, 392, 494, 587, 784, 988) + tone(98, t) * .35 * fall(t, 3)),
    REVEAL_MYTHIC(2.6, t -> arpeggio(t, 262, 330, 392, 523, 659, 784, 1047, 1319)
            + (tone(65, t) + tone(98, t)) * .4 * fall(t, 1.6) + noise(t) * .12 * fall(t, 5)),
    HIT(.16, t -> noise(t) * .55 * fall(t, 30) + tone(150 - 400 * t, t) * .8 * fall(t, 20)),
    CRITICAL(.35, t -> noise(t) * .8 * fall(t, 18) + tone(110 - 150 * t, t) * fall(t, 9) + square(880, t) * .12 * fall(t, 22)),
    KNOCKOUT(.6, t -> tone(300 - 420 * t, t) * .7 * fall(t, 5) + noise(t) * .3 * fall(t, 12)),
    VICTORY(1.8, t -> arpeggio(t, 523, 523, 659, 784, 659, 784, 1047) + tone(131, t) * .25 * fall(t, 2)),
    DEFEAT(1.4, t -> bell(392, t, 0) + bell(370, t, .22) + bell(349, t, .44) + bell(262, t, .66)),
    FORGE(.7, t -> bell(1760, t, 0) * .7 + bell(1760, t, .25) * .7 + noise(t) * .3 * fall(t % .25, 40)),
    BREAK(.5, t -> noise(t) * .5 * fall(t, 9) + square(98, t) * .25 * fall(t, 8));

    private static final int RATE = 44100;
    private static final double VOLUME = .32;
    private static final BooleanProperty MUTED = new SimpleBooleanProperty(Boolean.getBoolean("blockbeast.muet"));
    /** Quelques voix : les sons se superposent sans jamais bloquer l'interface. */
    private static final ExecutorService VOICES = Executors.newFixedThreadPool(6, task -> {
        var thread = new Thread(task, "blockbeast-son");
        thread.setDaemon(true);
        return thread;
    });

    private final double seconds;
    private final DoubleUnaryOperator wave;
    private byte[] samples;

    Sound(double seconds, DoubleUnaryOperator wave) {
        this.seconds = seconds;
        this.wave = wave;
    }

    public static BooleanProperty muted() {
        return MUTED;
    }

    public void play() {
        if (!MUTED.get()) VOICES.execute(this::write);
    }

    private void write() {
        var format = new AudioFormat(RATE, 16, 1, true, false);
        try (SourceDataLine line = AudioSystem.getSourceDataLine(format)) {
            byte[] sound = samples();
            line.open(format, 8192);
            line.start();
            line.write(sound, 0, sound.length);
            line.drain();
        } catch (LineUnavailableException | IllegalArgumentException e) {
            MUTED.set(true); // pas de carte son : le jeu continue en silence
        }
    }

    synchronized byte[] samples() {
        if (samples != null) return samples;
        int count = (int) (seconds * RATE);
        samples = new byte[count * 2];
        for (int i = 0; i < count; i++) {
            double t = (double) i / RATE;
            double fadeOut = Math.min(1, (count - i) / (RATE * .01));
            // La tangente arrondit les crêtes au lieu de les couper.
            int value = (int) (Math.tanh(wave.applyAsDouble(t)) * fadeOut * VOLUME * Short.MAX_VALUE);
            samples[2 * i] = (byte) value;
            samples[2 * i + 1] = (byte) (value >> 8);
        }
        return samples;
    }

    // Briques de synthèse : t en secondes, résultat entre -1 et 1.

    private static double tone(double frequency, double t) {
        return Math.sin(2 * Math.PI * frequency * t);
    }

    private static double square(double frequency, double t) {
        return Math.signum(tone(frequency, t));
    }

    private static double fall(double t, double speed) {
        return Math.exp(-speed * t);
    }

    private static double noise(double t) {
        double x = Math.sin(t * 127_781.3) * 43_758.5453;
        return 2 * (x - Math.floor(x)) - 1;
    }

    private static double bell(double frequency, double t, double start) {
        double local = t - start;
        if (local < 0) return 0;
        return (tone(frequency, local) + .4 * tone(frequency * 2.01, local) + .2 * tone(frequency * 3.02, local)) * .5 * fall(local, 6);
    }

    private static double arpeggio(double t, double... notes) {
        double sum = 0;
        for (int i = 0; i < notes.length; i++) sum += bell(notes[i], t, i * .11);
        return sum;
    }
}
