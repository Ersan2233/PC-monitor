import QtQuick
import QtQuick3D
import PcHardware3D 1.0

// Vereiste 57: usage of OpenGL or other 3D engine
// This scene uses Qt Quick 3D models, physically based materials, lights, cameras and custom C++ meshes.
Item {
    id: root
    width: 640
    height: 480

    // Live hardwarewaarden vanuit de bestaande CoreTemp-monitor.
    // Geen vaste voorbeeldmetingen: onbekende sensoren worden als N/A getoond.
    readonly property bool liveConnected: typeof statsBridge !== "undefined" && statsBridge && statsBridge.connected
    readonly property real cpuTemp: liveConnected && statsBridge.cpuTempAvailable ? statsBridge.cpuTemp : 0.0
    readonly property real gpuTemp: liveConnected && statsBridge.gpuTempAvailable ? statsBridge.gpuTemp : 0.0
    readonly property real gpuLoad: liveConnected && statsBridge.gpuLoadAvailable ? statsBridge.gpuLoad : 0.0
    readonly property real ramUsage: liveConnected && statsBridge.ramAvailable ? statsBridge.ramUsage : 0.0
    readonly property real gpuFanPercent: liveConnected && statsBridge.gpuFanAvailable ? statsBridge.gpuFanPercent : 0.0

    function thermalColor(val, minVal, maxVal) {
        var t = Math.max(0.0, Math.min(1.0, (val - minVal) / (maxVal - minVal)))
        var hue = (1.0 - t) * 0.55
        return Qt.hsla(hue, 0.92, 0.52, 1.0)
    }

    readonly property color cpuColor: liveConnected && statsBridge.cpuTempAvailable
                                      ? thermalColor(cpuTemp, 35.0, 90.0) : "#60748a"
    readonly property color gpuColor: liveConnected && statsBridge.gpuTempAvailable
                                      ? thermalColor(gpuTemp, 35.0, 88.0) : "#60748a"
    // Fan animation follows the available GPU fan percentage, not a fabricated RPM reading.
    readonly property real fanStepDeg: liveConnected && statsBridge.gpuFanAvailable
                                      ? Math.max(0.0, gpuFanPercent * 0.20) : 0.0

    // Herbruikbare component: Realistische 120mm ARGB Case Fan
    component CaseFan120: Node {
        id: fanRoot
        property real rpmSpeed: root.fanStepDeg
        property color ringColor: root.cpuColor
        property real fanScale: 0.96

        scale: Qt.vector3d(fanScale, fanScale, fanScale)

        // 1. Hol vierkant fan-frame (lucht en licht gaan er echt doorheen)
        Model {
            objectName: "Cooling"
            pickable: true
            geometry: FanFrameGeometry {}
            materials: [matteBlackMetal]
        }

        // 2. Subtiele ARGB lichtring: alle ringsegmenten zitten in één mesh.
        Model {
            geometry: FanRingGeometry {}
            position: Qt.vector3d(0, 0, 8.5)
            materials: PrincipledMaterial {
                baseColor: fanRoot.ringColor
                emissiveFactor: Qt.vector3d(fanRoot.ringColor.r * 1.6,
                                            fanRoot.ringColor.g * 1.6,
                                            fanRoot.ringColor.b * 1.6)
                roughness: 0.22
            }
        }

        // 3. Vier achterste stator-steunen naar de motor-hub
        Repeater3D {
            model: 4
            Model {
                source: "#Cube"
                property real ang: (index * Math.PI / 2) + Math.PI / 4
                position: Qt.vector3d(Math.cos(ang) * 28, Math.sin(ang) * 28, -8.5)
                eulerRotation.z: index * 90 + 45
                scale: Qt.vector3d(0.32, 0.028, 0.022)
                materials: [matteBlackMetal]
            }
        }

        // 4. Draaiende rotor-assemblage (hub + 9 gebogen fan-bladen)
        Node {
            id: rotor
            FrameAnimation {
                running: fanRoot.rpmSpeed > 0.05
                onTriggered: rotor.eulerRotation.z -= fanRoot.rpmSpeed
            }

            // Centrale rotor-cilinder
            Model {
                source: "#Cylinder"
                eulerRotation.x: 90
                scale: Qt.vector3d(0.28, 0.16, 0.28)
                materials: [matteBlackMetal]
            }

            // Geborsteld aluminium middenlogo-kapje
            Model {
                source: "#Cylinder"
                position: Qt.vector3d(0, 0, 8.2)
                eulerRotation.x: 90
                scale: Qt.vector3d(0.18, 0.015, 0.18)
                materials: [brushedAluminum]
            }

            // 9 aerodynamische fan-bladen worden als één samengestelde mesh getekend.
            Model {
                geometry: FanRotorGeometry {}
                materials: [fanBladeMaterial]
            }
        }
    }

    View3D {
        id: view3d
        anchors.fill: parent
        anchors.rightMargin: detailsPanel.width + 12

        environment: SceneEnvironment {
            clearColor: "#0c0f16"
            backgroundMode: SceneEnvironment.Color
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.High
        }

        PerspectiveCamera {
            id: camera
            property real distance: 560
            position: Qt.vector3d(0, 15, distance)
            eulerRotation.x: -3
        }

        // Studio Key & Rim Lighting
        DirectionalLight {
            eulerRotation: Qt.vector3d(-30, -40, 0)
            brightness: 1.45
            color: "#f2f6ff"
        }

        DirectionalLight {
            eulerRotation: Qt.vector3d(20, 135, 0)
            brightness: 0.55
            color: "#8ab4ff"
        }

        // Interieur RGB-verlichting vanuit CPU & GPU
        PointLight {
            position: Qt.vector3d(-15, 65, -10)
            color: root.cpuColor
            brightness: 4.2
            quadraticFade: 0.00045
        }

        PointLight {
            position: Qt.vector3d(-25, -35, 10)
            color: root.gpuColor
            brightness: 3.2
            quadraticFade: 0.00055
        }

        // --- MATERIALEN ---
        PrincipledMaterial {
            id: matteBlackMetal
            baseColor: "#1a1e26"
            metalness: 0.68
            roughness: 0.40
        }

        PrincipledMaterial {
            id: gunmetalSteel
            baseColor: "#2b313d"
            metalness: 0.78
            roughness: 0.34
        }

        PrincipledMaterial {
            id: fanBladeMaterial
            baseColor: "#262c36"
            metalness: 0.35
            roughness: 0.32
        }

        PrincipledMaterial {
            id: darkPcbMaterial
            baseColor: "#111419"
            metalness: 0.18
            roughness: 0.62
        }

        PrincipledMaterial {
            id: brushedAluminum
            baseColor: "#7c8594"
            metalness: 0.88
            roughness: 0.24
        }

        PrincipledMaterial {
            id: copperMaterial
            baseColor: "#c87544"
            metalness: 0.90
            roughness: 0.25
        }

        PrincipledMaterial {
            id: braidedTubeMaterial
            baseColor: "#161920"
            metalness: 0.12
            roughness: 0.75
        }

        PrincipledMaterial {
            id: goldContactMaterial
            baseColor: "#d4af37"
            metalness: 0.95
            roughness: 0.20
        }

        PrincipledMaterial {
            id: temperedGlass
            baseColor: "#89b4d8"
            opacity: 0.13
            metalness: 0.08
            roughness: 0.05
        }

        // --- HOOFDGROEP VAN DE PC (SOEPEL DRAAIBAAR) ---
        Node {
            id: pcRig
            eulerRotation.y: -34
            eulerRotation.x: 6

            // =========================================================
            // 1. ATX MID-TOWER BEHUIZING & CHASSIS DETAILS
            // =========================================================
            // Bodemplaat + 4 rubberen case-pootjes
            Model {
                source: "#Cube"
                position: Qt.vector3d(0, -184, 0)
                scale: Qt.vector3d(1.88, 0.08, 3.76)
                materials: [matteBlackMetal]
            }
            Repeater3D {
                model: 4
                Model {
                    source: "#Cylinder"
                    position: Qt.vector3d((index % 2 === 0 ? -74 : 74), -193, (index < 2 ? 148 : -148))
                    scale: Qt.vector3d(0.28, 0.12, 0.28)
                    materials: [gunmetalSteel]
                }
            }

            // Bovenframe + geperforeerd top-rooster + Front I/O knoppen
            Model {
                source: "#Cube"
                position: Qt.vector3d(0, 186, 0)
                scale: Qt.vector3d(1.88, 0.08, 3.76)
                materials: [matteBlackMetal]
            }
            // Power button + USB-poorten bovenop vooraan
            Model {
                source: "#Cylinder"
                position: Qt.vector3d(-58, 190.5, 152)
                scale: Qt.vector3d(0.11, 0.02, 0.11)
                materials: [brushedAluminum]
            }
            Model {
                source: "#Cube"
                position: Qt.vector3d(-36, 190.2, 152)
                scale: Qt.vector3d(0.14, 0.015, 0.05)
                materials: [gunmetalSteel]
            }
            Model {
                source: "#Cube"
                position: Qt.vector3d(-18, 190.2, 152)
                scale: Qt.vector3d(0.14, 0.015, 0.05)
                materials: [gunmetalSteel]
            }

            // Achterpaneel (met PCIe brackets & I/O-uitsparing)
            Model {
                source: "#Cube"
                position: Qt.vector3d(0, 0, -184)
                scale: Qt.vector3d(1.88, 3.70, 0.07)
                materials: [matteBlackMetal]
            }
            // 7 PCIe slot brackets aan de achterkant
            Repeater3D {
                model: 7
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(20, -15 - index * 13, -186)
                    scale: Qt.vector3d(0.75, 0.08, 0.03)
                    materials: [gunmetalSteel]
                }
            }
            // PSU montageplaat onderaan achterzijde
            Model {
                source: "#Cube"
                position: Qt.vector3d(0, -146, -186)
                scale: Qt.vector3d(1.45, 0.68, 0.03)
                materials: [gunmetalSteel]
            }

            // Rechter gesloten zijpaneel + moederbord-tray
            Model {
                source: "#Cube"
                position: Qt.vector3d(90, 0, 0)
                scale: Qt.vector3d(0.07, 3.70, 3.72)
                materials: [matteBlackMetal]
            }
            Model {
                source: "#Cube"
                position: Qt.vector3d(76, 18, -12)
                scale: Qt.vector3d(0.04, 3.25, 3.25)
                materials: [gunmetalSteel]
            }

            // PSU Shroud (met schuine voorkant voor front radiator ruimte)
            Model {
                source: "#Cube"
                position: Qt.vector3d(-4, -148, -22)
                scale: Qt.vector3d(1.76, 0.66, 3.15)
                materials: [matteBlackMetal]
            }
            // Zichtbare PSU unit door uitsparing in shroud
            Model {
                objectName: "PSU"
                pickable: true
                source: "#Cube"
                position: Qt.vector3d(8, -148, -118)
                scale: Qt.vector3d(1.42, 0.58, 1.15)
                materials: [gunmetalSteel]
            }
            // PSU zijlabel accent
            Model {
                source: "#Cube"
                position: Qt.vector3d(-64, -148, -118)
                scale: Qt.vector3d(0.02, 0.34, 0.85)
                materials: [brushedAluminum]
            }

            // Voorste chassis-stijlen & filterframe
            Model {
                source: "#Cube"
                position: Qt.vector3d(-89, 0, 183)
                scale: Qt.vector3d(0.10, 3.70, 0.10)
                materials: [matteBlackMetal]
            }
            Model {
                source: "#Cube"
                position: Qt.vector3d(89, 0, 183)
                scale: Qt.vector3d(0.10, 3.70, 0.10)
                materials: [matteBlackMetal]
            }

            // Rubberen kabeldoorvoer-grommets naast het moederbord
            Repeater3D {
                model: 3
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(73, 85 - index * 68, 72)
                    scale: Qt.vector3d(0.05, 0.44, 0.22)
                    materials: [matteBlackMetal]
                }
            }

            // =========================================================
            // 2. ATX MOEDERBORD & VRM / M.2 ARCHITECTUUR
            // =========================================================
            Node {
                position: Qt.vector3d(71, 25, -42)

                // Hoofd-PCB
                Model {
                    objectName: "Motherboard"
                    pickable: true
                    source: "#Cube"
                    scale: Qt.vector3d(0.05, 2.55, 2.15)
                    materials: [darkPcbMaterial]
                }

                // Rear I/O Shroud + VRM Heatsink (boven + links van CPU)
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(-8, 55, -86)
                    scale: Qt.vector3d(0.24, 1.18, 0.36)
                    materials: [gunmetalSteel]
                }
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(-10, 108, -22)
                    scale: Qt.vector3d(0.22, 0.28, 1.05)
                    materials: [brushedAluminum]
                }
                // Koelribben op VRM heatsink
                Repeater3D {
                    model: 6
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(-21, 108, -62 + index * 16)
                        scale: Qt.vector3d(0.04, 0.26, 0.05)
                        materials: [gunmetalSteel]
                    }
                }

                // Chipset Heatsink (rechtsonder op moederbord)
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(-6, -78, 52)
                    scale: Qt.vector3d(0.14, 0.65, 0.68)
                    materials: [gunmetalSteel]
                }

                // M.2 NVMe SSD Heatsink (tussen CPU en GPU)
                Model {
                    objectName: "Storage"
                    pickable: true
                    source: "#Cube"
                    position: Qt.vector3d(-6, -8, -10)
                    scale: Qt.vector3d(0.12, 0.22, 0.88)
                    materials: [brushedAluminum]
                }

                // Versterkt metalen PCIe x16 slot
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(-5, -36, -15)
                    scale: Qt.vector3d(0.12, 0.10, 1.18)
                    materials: [brushedAluminum]
                }

                // 24-pins ATX moederbord-connector + gebogen voedingskabel
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(-8, 35, 96)
                    scale: Qt.vector3d(0.18, 0.56, 0.14)
                    materials: [matteBlackMetal]
                }
                Model {
                    geometry: CurvedTubeGeometry {
                        p0: Qt.vector3d(-12, 35, 96)
                        p1: Qt.vector3d(-34, 35, 104)
                        p2: Qt.vector3d(-32, 35, 118)
                        p3: Qt.vector3d(4, 35, 114)
                        radius: 6.2
                    }
                    materials: [braidedTubeMaterial]
                }
            }

            // =========================================================
            // 3. CPU AIO WATERKOELER (POMPBLOK + SLANGEN + 360 RADIATOR)
            // =========================================================
            // CPU Pompblok assemblage
            Node {
                position: Qt.vector3d(58, 65, -45)

                // Koperen coldplate basis
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(7, 0, 0)
                    scale: Qt.vector3d(0.08, 0.58, 0.58)
                    materials: [copperMaterial]
                }
                // Pompbehuizing
                Model {
                    objectName: "CPU"
                    pickable: true
                    source: "#Cylinder"
                    position: Qt.vector3d(-4, 0, 0)
                    eulerRotation.z: 90
                    scale: Qt.vector3d(0.62, 0.24, 0.62)
                    materials: [matteBlackMetal]
                }
                // Temperatuur-gestuurde RGB-ring op pompblok
                Model {
                    source: "#Cylinder"
                    position: Qt.vector3d(-16.5, 0, 0)
                    eulerRotation.z: 90
                    scale: Qt.vector3d(0.54, 0.03, 0.54)
                    materials: PrincipledMaterial {
                        baseColor: root.cpuColor
                        emissiveFactor: Qt.vector3d(root.cpuColor.r * 2.3,
                                                    root.cpuColor.g * 2.3,
                                                    root.cpuColor.b * 2.3)
                        roughness: 0.15
                    }
                }
                // Binnenste spiegelkapje
                Model {
                    source: "#Cylinder"
                    position: Qt.vector3d(-17.8, 0, 0)
                    eulerRotation.z: 90
                    scale: Qt.vector3d(0.40, 0.02, 0.40)
                    materials: [gunmetalSteel]
                }
                // Haakse slangfittingen aan de onder-/zijkant van het pompblok
                Model {
                    source: "#Cylinder"
                    position: Qt.vector3d(-6, -24, 16)
                    scale: Qt.vector3d(0.11, 0.14, 0.11)
                    materials: [brushedAluminum]
                }
                Model {
                    source: "#Cylinder"
                    position: Qt.vector3d(-6, -24, 28)
                    scale: Qt.vector3d(0.11, 0.14, 0.11)
                    materials: [brushedAluminum]
                }
            }

            // Twee realistisch gebogen gevlochten AIO-koelslangen (pomp -> top radiator)
            Model {
                geometry: CurvedTubeGeometry {
                    p0: Qt.vector3d(52, 36, -29)
                    p1: Qt.vector3d(12, 12, 22)
                    p2: Qt.vector3d(-8, 95, 92)
                    p3: Qt.vector3d(0, 156, 128)
                    radius: 4.8
                }
                materials: [braidedTubeMaterial]
            }
            Model {
                geometry: CurvedTubeGeometry {
                    p0: Qt.vector3d(52, 36, -17)
                    p1: Qt.vector3d(6, 18, 36)
                    p2: Qt.vector3d(-14, 102, 104)
                    p3: Qt.vector3d(0, 156, 140)
                    radius: 4.8
                }
                materials: [braidedTubeMaterial]
            }

            // 360mm Top Radiator + 3x Top Exhaust Fans
            Model {
                source: "#Cube"
                position: Qt.vector3d(0, 171, -10)
                scale: Qt.vector3d(1.18, 0.22, 3.15)
                materials: [matteBlackMetal]
            }
            Repeater3D {
                model: 3
                CaseFan120 {
                    position: Qt.vector3d(0, 150, 92 - index * 102)
                    eulerRotation.x: 90
                    fanScale: 0.94
                }
            }

            // =========================================================
            // 4. 4x DDR5 RGB RAM-MODULES (LIVE RAM-GEBRUIK)
            // =========================================================
            Repeater3D {
                model: 4
                Node {
                    position: Qt.vector3d(60, 66, 14 + index * 12)

                    // Gouden contactpinnen in DIMM-slot
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(8, 0, 0)
                        scale: Qt.vector3d(0.05, 1.02, 0.02)
                        materials: [goldContactMaterial]
                    }
                    // Zwarte aluminium heatspreader
                    Model {
                        objectName: "RAM"
                        pickable: true
                        source: "#Cube"
                        scale: Qt.vector3d(0.22, 1.08, 0.055)
                        materials: [gunmetalSteel]
                    }
                    // Zilveren accentstrip
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(-6, 0, 0)
                        scale: Qt.vector3d(0.04, 1.02, 0.062)
                        materials: [brushedAluminum]
                    }
                    // Dynamische RGB-lichtbalk aan de bovenkant (schaalt met ramUsage)
                    Model {
                        property real fillRatio: Math.max(0.08, root.ramUsage / 100.0)
                        source: "#Cube"
                        position: Qt.vector3d(-12.5, -53 + (106 * fillRatio) * 0.5, 0)
                        scale: Qt.vector3d(0.045, 1.06 * fillRatio, 0.058)
                        materials: PrincipledMaterial {
                            baseColor: "#38bdf8"
                            emissiveFactor: Qt.vector3d(0.35, 1.5, 2.4)
                            roughness: 0.18
                        }
                    }
                }
            }

            // =========================================================
            // 5. TRIPLE-FAN VIDEOKAART (GPU) + HEATPIPES + VOEDINGSKABEL
            // =========================================================
            Node {
                position: Qt.vector3d(16, -24, -28)

                // GPU PCB
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0, 15, 0)
                    scale: Qt.vector3d(1.06, 0.04, 2.48)
                    materials: [darkPcbMaterial]
                }
                // Geborsteld aluminium Backplate
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0, 19, 0)
                    scale: Qt.vector3d(1.08, 0.035, 2.50)
                    materials: [brushedAluminum]
                }
                // Aluminium koelblok met vinnen
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0, 2, 0)
                    scale: Qt.vector3d(1.02, 0.24, 2.42)
                    materials: [gunmetalSteel]
                }
                // Zichtbare koperen heatpipes langs de zijkant van de GPU
                Repeater3D {
                    model: 3
                    Model {
                        source: "#Cylinder"
                        position: Qt.vector3d(-51, -2 + index * 5, 0)
                        eulerRotation.x: 90
                        scale: Qt.vector3d(0.045, 2.35, 0.045)
                        materials: [copperMaterial]
                    }
                }
                // GPU Shroud (behuizing rondom de fans)
                Model {
                    objectName: "GPU"
                    pickable: true
                    source: "#Cube"
                    position: Qt.vector3d(0, -13, 0)
                    scale: Qt.vector3d(1.10, 0.10, 2.54)
                    materials: [matteBlackMetal]
                }
                // GPU RGB-accentbalk aan de zichtzijde (kleurt op basis van gpuTemp)
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(-55.5, 11, 0)
                    scale: Qt.vector3d(0.03, 0.08, 2.32)
                    materials: PrincipledMaterial {
                        baseColor: root.gpuColor
                        emissiveFactor: Qt.vector3d(root.gpuColor.r * 2.3,
                                                    root.gpuColor.g * 2.3,
                                                    root.gpuColor.b * 2.3)
                        roughness: 0.18
                    }
                }
                // 3 echte open GPU-ventilatoren aan de onderzijde
                Repeater3D {
                    model: 3
                    CaseFan120 {
                        position: Qt.vector3d(-2, -18.5, -78 + index * 78)
                        eulerRotation.x: 90
                        fanScale: 0.74
                        ringColor: root.gpuColor
                        rpmSpeed: (root.gpuLoad > 5) ? (root.fanStepDeg * 1.25) : 0.0
                    }
                }
                // 12VHPWR GPU-voedingskabel naar beneden door de PSU-shroud
                Model {
                    geometry: CurvedTubeGeometry {
                        p0: Qt.vector3d(-46, 12, 42)
                        p1: Qt.vector3d(-66, -15, 48)
                        p2: Qt.vector3d(-58, -75, 52)
                        p3: Qt.vector3d(-25, -125, 48)
                        radius: 4.6
                    }
                    materials: [braidedTubeMaterial]
                }
            }

            // =========================================================
            // 6. 3x FRONT INTAKE FANS + 1x REAR EXHAUST FAN
            // =========================================================
            // 3x Front 120mm Intake Fans (volledig open, licht & interieur zichtbaar)
            Repeater3D {
                model: 3
                CaseFan120 {
                    position: Qt.vector3d(0, 108 - index * 104, 172)
                    fanScale: 0.98
                }
            }

            // 1x Rear 120mm Exhaust Fan
            CaseFan120 {
                position: Qt.vector3d(-6, 72, -172)
                fanScale: 0.92
            }

            // =========================================================
            // 7. GEHARD GLAS ZIJPANEEL & VOORPANEEL (ALS LAATSTE)
            // =========================================================
            // Linker glazen zijpaneel met zwarte rand
            Model {
                source: "#Cube"
                position: Qt.vector3d(-91, 0, 0)
                scale: Qt.vector3d(0.025, 3.64, 3.64)
                materials: [temperedGlass]
            }
            // Subtiel getint glazen voorpaneel voor de front fans
            Model {
                source: "#Cube"
                position: Qt.vector3d(0, 0, 185)
                scale: Qt.vector3d(1.76, 3.64, 0.025)
                materials: [temperedGlass]
            }
        }
    }

    // Component inspector: details are updated by the custom Qt bridge.
    Rectangle {
        id: detailsPanel
        width: 286
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 10
        radius: 12
        color: "#e9111927"
        border.color: "#526b8b"
        border.width: 1

        Column {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            Text {
                text: "PC COMPONENT INSPECTOR"
                color: "#dce8f8"
                font.pixelSize: 15
                font.bold: true
            }
            Rectangle {
                width: parent.width
                height: 28
                radius: 6
                color: root.liveConnected ? "#163a3025" : "#3a2a19"
                border.color: root.liveConnected ? "#348a69" : "#b47a3c"
                Text {
                    anchors.centerIn: parent
                    text: statsBridge.connectionStatus
                    color: root.liveConnected ? "#8de0b4" : "#ffd18a"
                    font.pixelSize: 10
                    font.bold: true
                }
            }
            Text {
                text: "SELECTED COMPONENT"
                color: "#8295ad"
                font.pixelSize: 10
                font.bold: true
            }
            Text {
                text: statsBridge.selectedComponent
                color: "#ffffff"
                font.pixelSize: 22
                font.bold: true
            }
            Rectangle { width: parent.width; height: 1; color: "#38475e" }
            Text {
                width: parent.width
                text: statsBridge.detailText
                color: "#d6e0ee"
                font.pixelSize: 13
                wrapMode: Text.Wrap
            }
            Item { width: 1; height: 1 }
            Text {
                width: parent.width
                text: "Drag to rotate  •  Scroll to zoom\nDouble-click to reset  •  Click hardware to inspect"
                color: "#8193aa"
                font.pixelSize: 10
                wrapMode: Text.Wrap
            }
        }
    }

    // Vereiste 56: meaningful usage of a GUI (not just a screen that shows some text and a textfield)
    // Selectable 3D hardware uses Qt Quick 3D picking; dragging still rotates the PC smoothly.
    MouseArea {
        anchors.fill: view3d
        hoverEnabled: true
        property real lastX: 0
        property real lastY: 0
        property real pressX: 0
        property real pressY: 0
        property bool dragged: false

        onPressed: (mouse) => {
            lastX = mouse.x
            lastY = mouse.y
            pressX = mouse.x
            pressY = mouse.y
            dragged = false
        }

        onPositionChanged: (mouse) => {
            if (pressed) {
                var dx = mouse.x - lastX
                var dy = mouse.y - lastY
                if (Math.abs(mouse.x - pressX) + Math.abs(mouse.y - pressY) > 4)
                    dragged = true
                if (dragged) {
                    pcRig.eulerRotation.y += dx * 0.40
                    pcRig.eulerRotation.x = Math.max(-45, Math.min(45, pcRig.eulerRotation.x + dy * 0.40))
                }
                lastX = mouse.x
                lastY = mouse.y
            }
        }

        onClicked: (mouse) => {
            if (!dragged) {
                var hit = view3d.pick(mouse.x, mouse.y)
                if (hit && hit.objectHit && hit.objectHit.objectName.length > 0)
                    statsBridge.selectComponent(hit.objectHit.objectName)
            }
        }

        onWheel: (wheel) => {
            camera.distance = Math.max(300, Math.min(900, camera.distance - wheel.angleDelta.y * 0.25))
        }

        onDoubleClicked: {
            pcRig.eulerRotation.y = -34
            pcRig.eulerRotation.x = 6
            camera.distance = 560
        }
    }
}
