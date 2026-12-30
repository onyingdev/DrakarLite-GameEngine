```mermaid
flowchart TD
    scene["Scene"] -->|"owns"| pool["EntityPool"]

    pool -->|"owns, shared by all entities"| components["Components"]
    pool -->|"owns"| entities["Entities"]

    components --> mesh["Mesh"]
    components --> audio["Audio"]
    components --> script["Script<br/>count, speed, maxHealth"]

    entities --> data["Private data, one per entity<br/>position, velocity, health"]

    script -.->|"creates them and hands out starting values"| entities
```
