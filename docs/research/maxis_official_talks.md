# Official EA / Maxis Talks & Architecture Notes

Summary of publicly presented *The Sims 4* engineering talks and official EA articles describing how the engine works behind the scenes.

## Key GDC Talks & Articles
1. **"Concurrent Interactions in The Sims 4" (GDC 2014)** — Peter Ingebretson & Max Rebuschatis
   - Explains **multitasking** via data-driven **constraints** combined with intersections and unions (e.g. sit on sofa + eat + watch TV + talk simultaneously).
   - **Posture Graph**: every Sim posture (*standing*, *sitting on couch*, *carrying drink*, *in bed*) is a node; transitions (including pathfinding!) are edges.
   - Planning uses **Dijkstra search** weighted by distance, routing cost, and social preferences (e.g. choosing to sit next to a friend).
2. **Multi-Actor Behavior Sequencing (GDC)** — Brian Bell
   - Decouples logical simulation (Python) from presentation (animations/audio) so group conversations and multi-Sim scenes stay synchronized naturally.
3. **SmartSim Architecture**
   - Classic needs/motives-driven autonomy loop filtered through an **emotional state layer** (buffs → mood → autonomous interaction scoring bias).
4. **Routing & Locomotion**
   - Smooth 360° dynamic turning while moving rather than stop-turn-walk; upper-body gestures blend over lower-body locomotion/posture clips.
5. **Lighting & Room Detection**
   - Uses **room detection** (enclosed wall/ceiling boundaries) to control interior/exterior lighting propagation and occlusion.
   - Objects pair light resources with **vertex painting** on 3D meshes to modulate ambient light and shadows.
6. **Build Mode**
   - Rigid spatial grid, footprint/slot snapping rules, room enclosure checks, dynamic cost calculation, and undo/redo state stacks live primarily in C++ with XML/JSON tuning exposed to Python.

## References
- GDC Vault: *Concurrent Interactions in The Sims 4* (Peter Ingebretson, Max Rebuschatis)
- GDC Vault: Brian Bell on multi-actor behavior sequencing
- Official EA blog post on *The Sims 4* Posture Graph & SmartSim
