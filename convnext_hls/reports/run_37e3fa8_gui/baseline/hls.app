<project xmlns="com.autoesl.autopilot.project" name="cn37_baseline" top="convnext_top">
    <includePaths/>
    <libraryPaths/>
    <Simulation>
        <SimFlow name="csim" csimMode="0" lastCsimMode="0"/>
    </Simulation>
    <files xmlns="">
        <file name="../../ConvNext/convnext_hls/test_convnext.cpp" sc="0" tb="1" cflags=" -std=c++11 -DCN_OPT=0 -Wno-unknown-pragmas" csimflags=" -Wno-unknown-pragmas" blackbox="false"/>
        <file name="ConvNext/convnext_hls/convnext.cpp" sc="0" tb="false" cflags="-std=c++11 -DCN_OPT=0" csimflags="" blackbox="false"/>
    </files>
    <solutions xmlns="">
        <solution name="solution1" status="active"/>
    </solutions>
</project>

