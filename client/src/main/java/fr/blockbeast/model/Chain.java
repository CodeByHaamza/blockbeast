package fr.blockbeast.model;

import java.util.List;

/** Les contrôles que chacun peut refaire chez soi sur une suite de blocs. */
public final class Chain {
    private Chain() {}

    /**
     * L'indice du premier bloc fautif, ou -1 si tout se tient. La suite peut commencer au milieu de
     * la chaîne : le lien du premier bloc n'est alors pas vérifiable.
     */
    public static int firstFault(List<Block> blocks) {
        for (int i = 0; i < blocks.size(); i++) {
            Block block = blocks.get(i);
            boolean linked = i > 0 ? block.follows(blocks.get(i - 1)) : block.id() > 0 || block.follows(null);
            if (!block.isIntact() || !linked) return i;
        }
        return -1;
    }
}
