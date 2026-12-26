// Aurora's replacement road has two mesh-UV layers. Its reflective layer
// is a direct texgen, distinct from the projected layer in the course model.
export function compileSoftRoad(material: any, omitIndirectReflection = false) {
    const stages = material.gxMaterial?.tevStages;
    if (!stages || stages.length !== 2) return null;
    const [reflection, surface] = stages;
    if (omitIndirectReflection && !reflection.indTexMatrix) return null;
    const channel = material.gxMaterial.lightChannels?.[0];
    if (!channel || channel.colorChannel.lightingEnabled ||
        channel.alphaChannel.lightingEnabled) return null;
    const inputs = (stage: any, channel: string) =>
        'ABCD'.split('').map(c => stage[channel + 'In' + c]).join(',');
    if (inputs(reflection, 'color') !== '15,8,14,15' ||
        inputs(surface, 'color') !== '15,8,10,0' ||
        reflection.colorScale !== 1 || ![0, 3].includes(surface.colorScale) ||
        reflection.konstColorSel !== 12 ||
        inputs(reflection, 'alpha') !== '7,4,5,7' ||
        inputs(surface, 'alpha') !== '5,7,7,7' ||
        ![0, 4].includes(surface.channelId)) return null;
    const identity = (table: number[]) => table?.every((v, i) => v === i);
    if (!stages.every((stage: any) => stage.colorOp === 0 && stage.colorBias === 0 &&
            stage.colorClamp && stage.colorRegId === 0 && stage.alphaOp === 0 &&
            stage.alphaBias === 0 && stage.alphaScale === 0 && stage.alphaRegId === 0 &&
            identity(stage.texSwapTable) && identity(stage.rasSwapTable))) return null;
    if (!stages.every((stage: any) => {
        const gen = material.gxMaterial.texGens[stage.texCoordId];
        const direct = gen && gen.source >= 4 && gen.source <= 11 && gen.type === 1 &&
            material.texSrts[stage.texCoordId]?.mapMode === 0;
        const projectedReflection = omitIndirectReflection && stage === reflection &&
            gen?.source === 0 && gen.type === 0 &&
            material.texSrts[stage.texCoordId]?.mapMode === 2;
        return (direct || projectedReflection) && material.samplers[stage.texMap];
    })) return null;
    const k = material.colorConstants[0];
    const constant = [k.r, k.g, k.b, 0].reduce((word, value, index) =>
        word | (Math.round(value * 255) << (index * 8)), 0) >>> 0;
    const rows = [
        [3 | (14 << 4), 14, 0, 1, 0, constant, 1, 0],
        [4 | (0 << 4) | (15 << 8), 0, 0, 8, 0, 0, 0, 0],
    ];
    const half = surface.colorScale === 3;
    if (omitIndirectReflection) {
        // Requested visual policy. The circular map is only a reflection
        // contribution. Remove that term before the surface's final scale.
        return {
            primaryMap: surface.texMap,
            primaryCoord: surface.texCoordId,
            secondaryMap: -1,
            secondaryCoord: -1,
            tevProgram: {bufferRgb: 0, bufferAlpha: 0,
                stages: [[3, 0, 0, 1, 0, 0, 0, 0]]},
            raster: half ? {scale: [.5, .5, .5], offset: [0, 0, 0]} : undefined,
            indirectPending: false,
            reflectionRemoved: true,
        };
    }
    if (half) {
        // Halve the clamped reflection and raster endpoint independently.
        // Halving after an ordinary saturated addition would lose highlights.
        rows.splice(1, 0, [15 | (14 << 4), 15, 0, 1, 0, 0x80808080, 0, 0]);
    }
    return {
        primaryMap: reflection.texMap,
        primaryCoord: reflection.texCoordId,
        secondaryMap: surface.texMap,
        secondaryCoord: surface.texCoordId,
        tevProgram: {bufferRgb: 0, bufferAlpha: 0, stages: rows},
        raster: half ? {scale: [.5, .5, .5], offset: [0, 0, 0]} : undefined,
        indirectPending: stages.some((stage: any) => stage.indTexMatrix !== 0),
        reflectionRemoved: false,
    };
}
