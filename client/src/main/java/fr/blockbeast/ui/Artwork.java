package fr.blockbeast.ui;

import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayDeque;
import java.util.Deque;
import java.util.HashMap;
import java.util.Map;
import java.util.stream.Stream;
import javafx.scene.Group;
import javafx.scene.Node;
import javafx.scene.SnapshotParameters;
import javafx.scene.image.Image;
import javafx.scene.paint.Color;
import javafx.scene.paint.CycleMethod;
import javafx.scene.paint.LinearGradient;
import javafx.scene.paint.Paint;
import javafx.scene.paint.Stop;
import javafx.scene.shape.Ellipse;
import javafx.scene.shape.Polygon;
import javafx.scene.shape.Polyline;
import javafx.scene.shape.Rectangle;
import javafx.scene.shape.Shape;
import javafx.scene.shape.StrokeLineCap;
import javafx.scene.shape.StrokeLineJoin;
import javafx.scene.transform.Scale;
import javax.xml.stream.XMLInputFactory;
import javax.xml.stream.XMLStreamConstants;
import javax.xml.stream.XMLStreamException;
import javax.xml.stream.XMLStreamReader;

/**
 * Lit les dessins SVG des cartes. JavaFX ne sait pas le faire ; il suffit ici des quelques formes
 * que produit tools/gen_card_art.py.
 */
public final class Artwork {
    public static final double WIDTH = 400;
    public static final double HEIGHT = 300;
    private static final double RESOLUTION = 1.5;
    private static final Map<String, Image> CACHE = new HashMap<>();

    private Artwork() {}

    /** Le dessin demandé, en image. À appeler sur le thread de JavaFX. */
    public static Image of(String name) {
        return CACHE.computeIfAbsent(name, Artwork::render);
    }

    private static Image render(String name) {
        Group drawing = parse(name);
        drawing.setClip(new Rectangle(WIDTH, HEIGHT));
        var parameters = new SnapshotParameters();
        parameters.setTransform(new Scale(RESOLUTION, RESOLUTION));
        return drawing.snapshot(parameters, null);
    }

    static Group parse(String name) {
        try (InputStream file = Artwork.class.getResourceAsStream("/fr/blockbeast/cards/" + name + ".svg")) {
            if (file == null) throw new IllegalArgumentException("dessin absent : " + name);
            return new Parser(XMLInputFactory.newFactory().createXMLStreamReader(file, "UTF-8")).parse();
        } catch (IOException | XMLStreamException e) {
            throw new IllegalStateException("dessin illisible : " + name, e);
        }
    }

    private static final class Parser {
        private final XMLStreamReader xml;
        private final Deque<Group> groups = new ArrayDeque<>();
        private final Deque<String> fills = new ArrayDeque<>();
        private Stop[] sky = {};

        Parser(XMLStreamReader xml) {
            this.xml = xml;
        }

        Group parse() throws XMLStreamException {
            Group root = new Group();
            groups.push(root);
            fills.push("#000000");
            while (xml.hasNext()) {
                int event = xml.next();
                if (event == XMLStreamConstants.START_ELEMENT) open();
                else if (event == XMLStreamConstants.END_ELEMENT && xml.getLocalName().equals("g")) {
                    groups.pop();
                    fills.pop();
                }
            }
            return root;
        }

        private void open() {
            switch (xml.getLocalName()) {
                case "g" -> {
                    Group group = new Group();
                    translate(group, xml.getAttributeValue(null, "transform"));
                    add(group);
                    groups.push(group);
                    fills.push(text("fill", fills.peek()));
                }
                case "stop" -> {
                    var stop = new Stop(number("offset", 0), Color.web(text("stop-color", "#000000")));
                    sky = Stream.concat(Stream.of(sky), Stream.of(stop)).toArray(Stop[]::new);
                }
                case "rect" -> paint(new Rectangle(number("width", 0), number("height", 0)));
                case "ellipse" -> paint(new Ellipse(number("cx", 0), number("cy", 0), number("rx", 0), number("ry", 0)));
                case "polygon" -> paint(new Polygon(points()));
                case "polyline" -> paint(new Polyline(points()));
                default -> { /* svg, defs, linearGradient : rien à dessiner */ }
            }
        }

        private void paint(Shape shape) {
            shape.setFill(color(text("fill", fills.peek())));
            shape.setStroke(color(text("stroke", "none")));
            shape.setStrokeWidth(number("stroke-width", 1));
            shape.setStrokeLineJoin(StrokeLineJoin.ROUND);
            shape.setStrokeLineCap(StrokeLineCap.ROUND);
            add(shape);
        }

        private void add(Node node) {
            node.setOpacity(number("opacity", 1));
            groups.peek().getChildren().add(node);
        }

        private Paint color(String value) {
            if (value.equals("none")) return null;
            return value.startsWith("url") ? new LinearGradient(0, 0, 0, 1, true, CycleMethod.NO_CYCLE, sky) : Color.web(value);
        }

        private static void translate(Group group, String transform) {
            if (transform == null) return;
            String[] parts = transform.replaceAll("[^0-9. -]", "").trim().split(" ");
            group.setTranslateX(Double.parseDouble(parts[0]));
            group.setTranslateY(Double.parseDouble(parts[1]));
        }

        private double[] points() {
            return Stream.of(text("points", "").trim().split("[ ,]+")).mapToDouble(Double::parseDouble).toArray();
        }

        private String text(String name, String fallback) {
            String value = xml.getAttributeValue(null, name);
            return value == null ? fallback : value;
        }

        private double number(String name, double fallback) {
            String value = xml.getAttributeValue(null, name);
            return value == null ? fallback : Double.parseDouble(value);
        }
    }
}
