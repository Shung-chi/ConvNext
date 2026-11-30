<project xmlns="com.autoesl.autopilot.project" name="cn37_smoke" top="convnext_top">
    <includePaths/>
    <libraryPaths/>
    <Simulation>
        <SimFlow name="csim" csimMode="0" lastCsimMode="0"/>
    </Simulation>
    <files xmlns="">
        <file name="../../ConvNext/convnext_hls/test_convnext.cpp" sc="0" tb="1" cflags=" -std=c++11 -DCN_OPT=1 -DCN_C=8 -DCN_H=5 -DCN_W=6 -DCN_TB_QUICK -Wno-unknown-pragmas" csimflags=" -Wno-unknown-pragmas" blackbox="false"/>
        <file name="ConvNext/convnext_hls/convnext.cpp" sc="0" tb="false" cflags="-std=c++11 -DCN_OPT=1 -DCN_C=8 -DCN_H=5 -DCN_W=6 -DCN_TB_QUICK" csimflags="" blackbox="false"/>
    </files>
    <solutions xmlns="">
        <solution name="solution1" status="active"/>
    </solutions>
</project>

