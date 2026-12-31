// The bit masks of the local players in each view, just after the tour takes a picture.
function NovaSplitCheck(first, second = 0, third = 0, fourth = 0) {
    var expected = [first];
    if (second) array_push(expected, second);
    if (third) array_push(expected, third);
    if (fourth) array_push(expected, fourth);
    var sight = global.NovaSight;
    if (sight == undefined || !array_equals(sight.groups, expected)) throw "expected views " + string(expected) + ", got " + string(sight == undefined ? [] : sight.groups);
}
