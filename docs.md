flowchart TD
    GO[GameObject<br/><i>node · scene = saved subtree</i>]
    GO -->|children| GO

    C[Components<br/><i>per instance · private state</i><br/>Transform · Mesh · ScriptInstance · Health]
    GO --> C

    subgraph ECS[ECS World · bulk tier]
        E[Entities<br/><i>IDs · most have no GameObject</i>]
        SC[SharedComponents<br/><i>by reference</i>]
        S[Systems<br/>Physics · Movement · RenderSubmit]
        E --> SC
        S -->|iterate| SC
    end
    GO -.->|handle| E

    subgraph RES[Resources · shared · ref-counted]
        R[Model · Texture · Sound · Text · ScriptCode]
        V[Variant<br/><i>copy-on-write</i>]
    end
    C -->|reference| R
    C -.->|make unique| V
    SC -->|reference| R

    AM[Asset Manager<br/><i>cache by path · reload in place</i>]
    VFS[VFS<br/><i>folders · paks · mods</i>]
    AM --> R
    VFS -->|bytes| AM

    