#include <vector>

int mapToScale(int parameterValue, const std::vector<int>& scale)
{
    // Ensure the scale isn't empty.
    if (scale.empty())
        return 0;

    int numDegrees = scale.size();
    int semitoneOffset = 0;
    
    if (parameterValue >= 0)
    {
        // Compute the octave and the index in the scale for positive values.
        int octave = parameterValue / numDegrees;
        int degreeIndex = parameterValue % numDegrees;
        semitoneOffset = octave * 12 + scale[degreeIndex];
    }
    else
    {
        // Handle negative parameter values symmetrically.
        int posValue = -parameterValue;
        int octave = posValue / numDegrees;
        int degreeIndex = posValue % numDegrees;
        semitoneOffset = -(octave * 12 + scale[degreeIndex]);
    }
    
    return semitoneOffset;
}
How It Works
Parameterization:
The function takes any vector of integers (scale) representing allowed intervals (in semitones) within one octave. For example, for a major scale you might pass {0, 2, 4, 5, 7, 9, 11}.

Octave Calculation:
The logic computes how many full octaves are covered by the parameterValue (i.e., integer division by numDegrees) and then determines the degree within the current octave (using modulus).

Negative Values:
It handles negative parameter values by mirroring the calculation.

Benefits
Flexibility:
You can now use the same mapping function for any scale. For a minor scale, just pass a different vector (e.g., {0, 2, 3, 5, 7, 8, 10}).

Scalability:
This approach easily scales beyond one octave and supports both positive and negative parameter values.